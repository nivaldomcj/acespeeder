#include "assets/extractor/program/CourseReader.hpp"

#include "assets/extractor/program/CourseAddresses.hpp"
#include "assets/extractor/program/X86Interpreter.hpp"
#include "assets/files/DataError.hpp"

#include <cmath>
#include <cstdint>

namespace ace::assets::extractor {

  namespace {

    using namespace course_addresses;
    using game::Building;
    using game::Course;
    using game::CourseSegment;
    using game::CrossSection;
    using game::Gate;
    using game::RoadKind;
    using game::RoadPlace;
    using game::TrackZone;
    using game::ZoneKind;

    // The room the original has for each.
    constexpr int MAX_SEGMENTS = 30;
    constexpr int MAX_ZONES = 16;

    constexpr std::uint32_t SHORT = 2;
    constexpr std::uint32_t WORD = 4;
    constexpr std::uint32_t PLACE_SIZE = 36;

    // The program's data, by its address in the original.
    class CourseData {
    public:
      CourseData(const ProgramMemory& memory, Edition edition)
          : memory(&memory), lower(DataLower(edition)) {}

      template <typename T>
      [[nodiscard]] T Read(std::uint32_t address) const {
        return memory->Read<T>(address - lower);
      }

    private:
      const ProgramMemory* memory;
      std::uint32_t lower;
    };

    int ReadShort(const CourseData& data, std::uint32_t address) {
      return data.Read<std::int16_t>(address);
    }

    float ReadFloat(const CourseData& data, std::uint32_t address) {
      return data.Read<float>(address);
    }

    // A number the original keeps as a float but that is always whole.
    int ReadWholeFloat(const CourseData& data, std::uint32_t address) {
      const float value = ReadFloat(data, address);
      constexpr float LIMIT = 1.0e6f;
      if (!(std::fabs(value) < LIMIT) || value != std::trunc(value)) {
        throw DataError("a course has a fraction where none belongs");
      }
      return static_cast<int>(value);
    }

    // The program about to run something for this course.
    X86Interpreter Prepare(ProgramMemory& memory, Edition edition, int stage,
                           int course) {
      const std::uint32_t lower = DataLower(edition);
      memory.Write(STAGE - lower, static_cast<std::int16_t>(stage));
      memory.Write(COURSE - lower, static_cast<std::int16_t>(course));

      const Code code = CodeOf(edition);
      X86Interpreter interpreter(memory);
      interpreter.Replace(code.floor, 0, [](X86Interpreter& x86) {
        x86.PushFloat(std::floor(x86.Argument<double>(0)));
      });
      interpreter.Replace(code.toInteger, 0, [](X86Interpreter& x86) {
        const double value = x86.PopFloat();
        constexpr double LIMIT = 0x1p63;
        if (!(std::fabs(value) < LIMIT)) {
          throw DataError("a course has a number that is far too large");
        }
        const auto whole =
            static_cast<std::uint64_t>(static_cast<std::int64_t>(value));
        x86.Set(X86Interpreter::Register::EAX,
                static_cast<std::uint32_t>(whole));
        x86.Set(X86Interpreter::Register::EDX,
                static_cast<std::uint32_t>(whole >> 32U));
      });
      return interpreter;
    }

    CrossSection ReadSection(const CourseData& data, std::uint32_t x,
                             std::uint32_t y) {
      CrossSection section;
      for (std::uint32_t i = 0; i < CrossSection::CORNERS; ++i) {
        section.x.at(i) = ReadFloat(data, x + WORD * i);
        section.y.at(i) = ReadFloat(data, y + WORD * i);
      }
      return section;
    }

    // The closing segment has no length and no marks: the original leaves
    // them to what the memory held before.
    RoadKind ReadRoadKind(const CourseData& data, std::uint32_t at) {
      const int kind = ReadShort(data, at);
      if (kind < 0 || kind > static_cast<int>(RoadKind::GAP)) {
        throw DataError("a course has a road of an unknown kind");
      }
      return static_cast<RoadKind>(kind);
    }

    CourseSegment ReadSegment(const CourseData& data, std::uint32_t i,
                              bool closing) {
      const std::uint32_t at = WORD * i;
      const std::uint32_t sectionAt = WORD * CrossSection::CORNERS * i;
      CourseSegment segment{
          .start =
              {
                  .x = ReadFloat(data, START_X + at),
                  .y = ReadFloat(data, START_Y + at),
                  .z = ReadFloat(data, START_Z + at),
              },
          .control =
              {
                  .x = ReadFloat(data, CONTROL_X + at),
                  .y = ReadFloat(data, CONTROL_Y + at),
                  .z = ReadFloat(data, CONTROL_Z + at),
              },
          .startBank = ReadFloat(data, START_BANK + at),
          .controlBank = ReadFloat(data, CONTROL_BANK + at),
          .kind = ReadRoadKind(data, KIND + SHORT * i),
          .startSection = ReadSection(data, START_SECTION_X + sectionAt,
                                      START_SECTION_Y + sectionAt),
          .endSection = ReadSection(data, END_SECTION_X + sectionAt,
                                    END_SECTION_Y + sectionAt),
      };
      const std::uint32_t surfacesAt =
          SURFACES + SHORT * CrossSection::CORNERS * i;
      for (std::uint32_t edge = 0; edge < CrossSection::CORNERS; ++edge) {
        segment.surfaces.at(edge) = ReadShort(data, surfacesAt + SHORT * edge);
      }
      if (!closing) {
        segment.length = ReadWholeFloat(data, LENGTH + at);
        segment.startsDifferent =
            ReadShort(data, STARTS_DIFFERENT + SHORT * i) != 0;
        segment.endsDifferent =
            ReadShort(data, ENDS_DIFFERENT + SHORT * i) != 0;
      }
      return segment;
    }

    // Four more numbers follow in memory, all worked out from these.
    RoadPlace ReadPlace(const CourseData& data, std::uint32_t at) {
      return {
          .segment = ReadShort(data, at),
          .along = ReadFloat(data, at + 4),
          .lane = ReadShort(data, at + 8),
          .across = ReadFloat(data, at + 12),
          .height = ReadFloat(data, at + 16),
      };
    }

    TrackZone ReadZone(const CourseData& data, std::uint32_t i) {
      const int kind = ReadShort(data, ZONE_KIND + SHORT * i);
      if (kind < 0 || kind > static_cast<int>(ZoneKind::RAMP)) {
        throw DataError("a course has a zone of an unknown kind");
      }
      const std::uint32_t pairAt = 2 * WORD * i;
      TrackZone zone{
          .kind = static_cast<ZoneKind>(kind),
          .segment = ReadWholeFloat(data, ZONE_SEGMENT + WORD * i),
          .begin = ReadFloat(data, ZONE_ENDS + WORD + pairAt),
          .end = ReadFloat(data, ZONE_ENDS + pairAt),
          .left = ReadFloat(data, ZONE_SIDES + pairAt),
          .right = ReadFloat(data, ZONE_SIDES + WORD + pairAt),
      };
      if (zone.kind == ZoneKind::RAMP) {
        zone.flight = {
            .ticks = ReadFloat(data, ZONE_FLIGHT_TICKS + WORD * i),
            .control = ReadPlace(data, ZONE_FLIGHT_CONTROL + PLACE_SIZE * i),
            .landing = ReadPlace(data, ZONE_FLIGHT_LANDING + PLACE_SIZE * i),
        };
      }
      return zone;
    }

    math::Vector3 ScaleArgument(const X86Interpreter& x86, std::uint32_t word) {
      return {
          .x = x86.Argument<float>(word),
          .y = x86.Argument<float>(word + 1),
          .z = x86.Argument<float>(word + 2),
      };
    }

  }  // namespace

  CourseReader::CourseReader(Bytes program, Edition edition)
      : loaded(program), edition(edition) {}

  int CourseReader::Stages() const {
    return edition == Edition::REMIX ? game::REMIX_STAGES : game::STAGES;
  }

  int CourseReader::CoursesPerStage() const {
    return edition == Edition::REMIX ? game::REMIX_COURSES_PER_STAGE
                                     : game::COURSES_PER_STAGE;
  }

  ProgramMemory CourseReader::RunTrack(int stage, int course) const {
    if (stage < 0 || stage >= Stages() || course < 0 ||
        course >= CoursesPerStage()) {
      throw DataError("there is no such course");
    }
    ProgramMemory memory = loaded;
    X86Interpreter interpreter = Prepare(memory, edition, stage, course);
    interpreter.Call(CodeOf(edition).buildTrack);
    return memory;
  }

  Course CourseReader::ReadTrack(const ProgramMemory& memory) const {
    const CourseData data(memory, edition);
    Course course{
        .laps = ReadShort(data, LAPS),
        .baseTime = data.Read<double>(BASE_TIME),
        .playerStart = ReadFloat(data, PLAYER_START),
        .rivalTime = ReadFloat(data, RIVAL_TIME),
        .scenerySet = ReadShort(data, SCENERY_SET),
        .music = ReadShort(data, MUSIC),
        .camera = ReadShort(data, CAMERA),
    };
    const int lastSegment = ReadShort(data, LAST_SEGMENT);
    const int zoneCount = ReadShort(data, ZONE_COUNT);
    if (lastSegment < 1 || lastSegment + 2 > MAX_SEGMENTS || zoneCount < 0 ||
        zoneCount > MAX_ZONES) {
      throw DataError("a course has more parts than the original has room");
    }
    const auto closing = static_cast<std::uint32_t>(lastSegment) + 1;
    for (std::uint32_t i = 0; i <= closing; ++i) {
      course.segments.push_back(ReadSegment(data, i, i == closing));
    }
    for (int i = 0; i < zoneCount; ++i) {
      course.zones.push_back(ReadZone(data, static_cast<std::uint32_t>(i)));
    }
    return course;
  }

  Course CourseReader::Read(int stage, int course) const {
    Course result = ReadTrack(RunTrack(stage, course));

    ProgramMemory memory = loaded;
    X86Interpreter interpreter = Prepare(memory, edition, stage, course);
    const Code code = CodeOf(edition);
    // Each takes its arguments off the stack: 8 words, then 7.
    interpreter.Replace(code.addGate, 8 * WORD, [&result](X86Interpreter& x86) {
      result.gates.push_back({
          .model = x86.Argument<std::int16_t>(0),
          .position = x86.Argument<float>(1),
          .followsSlope = x86.Argument<std::int16_t>(2) == 1,
          .spin = x86.Argument<float>(3),
          .height = x86.Argument<float>(7),
          .scale = ScaleArgument(x86, 4),
      });
    });
    interpreter.Replace(code.addBuilding, 7 * WORD,
                        [&result](X86Interpreter& x86) {
                          result.buildings.push_back({
                              .model = x86.Argument<std::int16_t>(0),
                              .position = x86.Argument<float>(1),
                              .sideways = x86.Argument<float>(2),
                              .turn = x86.Argument<float>(3),
                              .scale = ScaleArgument(x86, 4),
                          });
                        });
    interpreter.Run(code.placeScenery, code.sceneryPlaced);
    return result;
  }

}  // namespace ace::assets::extractor
