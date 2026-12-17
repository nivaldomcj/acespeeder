#include "assets/extractor/CourseReader.hpp"

#include "assets/DataError.hpp"
#include "assets/extractor/CourseAddresses.hpp"
#include "assets/extractor/X86Interpreter.hpp"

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

    int ReadShort(const ProgramMemory& memory, std::uint32_t address) {
      return memory.Read<std::int16_t>(address);
    }

    float ReadFloat(const ProgramMemory& memory, std::uint32_t address) {
      return memory.Read<float>(address);
    }

    // A number the original keeps as a float but that is always whole.
    int ReadWholeFloat(const ProgramMemory& memory, std::uint32_t address) {
      const float value = ReadFloat(memory, address);
      constexpr float LIMIT = 1.0e6f;
      if (!(std::fabs(value) < LIMIT) || value != std::trunc(value)) {
        throw DataError("a course has a fraction where none belongs");
      }
      return static_cast<int>(value);
    }

    X86Interpreter Prepare(ProgramMemory& memory, int stage, int course) {
      if (stage < 0 || stage >= game::STAGES || course < 0 ||
          course >= game::COURSES_PER_STAGE) {
        throw DataError("there is no such course");
      }
      memory.Write(STAGE, static_cast<std::int16_t>(stage));
      memory.Write(COURSE, static_cast<std::int16_t>(course));

      X86Interpreter interpreter(memory);
      interpreter.Replace(FLOOR, 0, [](X86Interpreter& x86) {
        x86.PushFloat(std::floor(x86.Argument<double>(0)));
      });
      interpreter.Replace(TO_INTEGER, 0, [](X86Interpreter& x86) {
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

    CrossSection ReadSection(const ProgramMemory& memory, std::uint32_t x,
                             std::uint32_t y) {
      CrossSection section;
      for (std::uint32_t i = 0; i < CrossSection::CORNERS; ++i) {
        section.x.at(i) = ReadFloat(memory, x + WORD * i);
        section.y.at(i) = ReadFloat(memory, y + WORD * i);
      }
      return section;
    }

    // The closing segment has no length and no marks: the original leaves
    // them to what the memory held before.
    RoadKind ReadRoadKind(const ProgramMemory& memory, std::uint32_t at) {
      const int kind = ReadShort(memory, at);
      if (kind < 0 || kind > static_cast<int>(RoadKind::GAP)) {
        throw DataError("a course has a road of an unknown kind");
      }
      return static_cast<RoadKind>(kind);
    }

    CourseSegment ReadSegment(const ProgramMemory& memory, std::uint32_t i,
                              bool closing) {
      const std::uint32_t at = WORD * i;
      const std::uint32_t sectionAt = WORD * CrossSection::CORNERS * i;
      CourseSegment segment{
          .start =
              {
                  .x = ReadFloat(memory, START_X + at),
                  .y = ReadFloat(memory, START_Y + at),
                  .z = ReadFloat(memory, START_Z + at),
              },
          .control =
              {
                  .x = ReadFloat(memory, CONTROL_X + at),
                  .y = ReadFloat(memory, CONTROL_Y + at),
                  .z = ReadFloat(memory, CONTROL_Z + at),
              },
          .startBank = ReadFloat(memory, START_BANK + at),
          .controlBank = ReadFloat(memory, CONTROL_BANK + at),
          .kind = ReadRoadKind(memory, KIND + SHORT * i),
          .startSection = ReadSection(memory, START_SECTION_X + sectionAt,
                                      START_SECTION_Y + sectionAt),
          .endSection = ReadSection(memory, END_SECTION_X + sectionAt,
                                    END_SECTION_Y + sectionAt),
      };
      const std::uint32_t surfacesAt =
          SURFACES + SHORT * CrossSection::CORNERS * i;
      for (std::uint32_t edge = 0; edge < CrossSection::CORNERS; ++edge) {
        segment.surfaces.at(edge) =
            ReadShort(memory, surfacesAt + SHORT * edge);
      }
      if (!closing) {
        segment.length = ReadWholeFloat(memory, LENGTH + at);
        segment.startsDifferent =
            ReadShort(memory, STARTS_DIFFERENT + SHORT * i) != 0;
        segment.endsDifferent =
            ReadShort(memory, ENDS_DIFFERENT + SHORT * i) != 0;
      }
      return segment;
    }

    // Four more numbers follow in memory, all worked out from these.
    RoadPlace ReadPlace(const ProgramMemory& memory, std::uint32_t at) {
      return {
          .segment = ReadShort(memory, at),
          .along = ReadFloat(memory, at + 4),
          .lane = ReadShort(memory, at + 8),
          .across = ReadFloat(memory, at + 12),
          .height = ReadFloat(memory, at + 16),
      };
    }

    TrackZone ReadZone(const ProgramMemory& memory, std::uint32_t i) {
      const int kind = ReadShort(memory, ZONE_KIND + SHORT * i);
      if (kind < 0 || kind > static_cast<int>(ZoneKind::RAMP)) {
        throw DataError("a course has a zone of an unknown kind");
      }
      const std::uint32_t pairAt = 2 * WORD * i;
      TrackZone zone{
          .kind = static_cast<ZoneKind>(kind),
          .segment = ReadWholeFloat(memory, ZONE_SEGMENT + WORD * i),
          .begin = ReadFloat(memory, ZONE_ENDS + WORD + pairAt),
          .end = ReadFloat(memory, ZONE_ENDS + pairAt),
          .left = ReadFloat(memory, ZONE_SIDES + pairAt),
          .right = ReadFloat(memory, ZONE_SIDES + WORD + pairAt),
      };
      if (zone.kind == ZoneKind::RAMP) {
        zone.flight = {
            .ticks = ReadFloat(memory, ZONE_FLIGHT_TICKS + WORD * i),
            .control = ReadPlace(memory, ZONE_FLIGHT_CONTROL + PLACE_SIZE * i),
            .landing = ReadPlace(memory, ZONE_FLIGHT_LANDING + PLACE_SIZE * i),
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

  CourseReader::CourseReader(Bytes program) : loaded(program) {}

  ProgramMemory CourseReader::RunTrack(int stage, int course) const {
    ProgramMemory memory = loaded;
    X86Interpreter interpreter = Prepare(memory, stage, course);
    interpreter.Call(BUILD_TRACK);
    return memory;
  }

  Course CourseReader::ReadTrack(const ProgramMemory& memory) {
    Course course{
        .laps = ReadShort(memory, LAPS),
        .baseTime = memory.Read<double>(BASE_TIME),
        .playerStart = ReadFloat(memory, PLAYER_START),
        .rivalTime = ReadFloat(memory, RIVAL_TIME),
        .scenerySet = ReadShort(memory, SCENERY_SET),
        .music = ReadShort(memory, MUSIC),
        .camera = ReadShort(memory, CAMERA),
    };
    const int lastSegment = ReadShort(memory, LAST_SEGMENT);
    const int zoneCount = ReadShort(memory, ZONE_COUNT);
    if (lastSegment < 1 || lastSegment + 2 > MAX_SEGMENTS || zoneCount < 0 ||
        zoneCount > MAX_ZONES) {
      throw DataError("a course has more parts than the original has room");
    }
    const auto closing = static_cast<std::uint32_t>(lastSegment) + 1;
    for (std::uint32_t i = 0; i <= closing; ++i) {
      course.segments.push_back(ReadSegment(memory, i, i == closing));
    }
    for (int i = 0; i < zoneCount; ++i) {
      course.zones.push_back(ReadZone(memory, static_cast<std::uint32_t>(i)));
    }
    return course;
  }

  Course CourseReader::Read(int stage, int course) const {
    Course result = ReadTrack(RunTrack(stage, course));

    ProgramMemory memory = loaded;
    X86Interpreter interpreter = Prepare(memory, stage, course);
    // Each takes its arguments off the stack: 8 words, then 7.
    interpreter.Replace(ADD_GATE, 8 * WORD, [&result](X86Interpreter& x86) {
      result.gates.push_back({
          .model = x86.Argument<std::int16_t>(0),
          .position = x86.Argument<float>(1),
          .followsSlope = x86.Argument<std::int16_t>(2) == 1,
          .spin = x86.Argument<float>(3),
          .height = x86.Argument<float>(7),
          .scale = ScaleArgument(x86, 4),
      });
    });
    interpreter.Replace(ADD_BUILDING, 7 * WORD, [&result](X86Interpreter& x86) {
      result.buildings.push_back({
          .model = x86.Argument<std::int16_t>(0),
          .position = x86.Argument<float>(1),
          .sideways = x86.Argument<float>(2),
          .turn = x86.Argument<float>(3),
          .scale = ScaleArgument(x86, 4),
      });
    });
    interpreter.Run(PLACE_SCENERY, SCENERY_PLACED);
    return result;
  }

}  // namespace ace::assets::extractor
