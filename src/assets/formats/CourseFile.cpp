#include "assets/formats/CourseFile.hpp"

#include "assets/files/DataError.hpp"
#include "assets/files/TextLines.hpp"

#include <array>
#include <cstddef>
#include <format>
#include <vector>

namespace ace::assets {

  namespace {

    using game::Building;
    using game::Course;
    using game::CourseSegment;
    using game::CrossSection;
    using game::Gate;
    using game::RoadKind;
    using game::RoadPlace;
    using game::TrackZone;
    using game::ZoneKind;

    constexpr std::array<std::string_view, 3> ZONE_NAMES{
        "boost",
        "jump",
        "ramp",
    };

    constexpr std::string_view HEADER =
        "# A course of AceSpeeder!, read from the player's copy of the game\n"
        "# by ace_extract. Course.hpp says what the values mean.\n";

    // More than any course has; a damaged count stops here.
    constexpr int MAX_PARTS = 1000;

    // Writes lines: a keyword, then values with a space before each.
    class LineWriter {
    public:
      LineWriter& Line(std::string_view keyword) {
        if (!text.empty()) {
          text += '\n';
        }
        text += keyword;
        return *this;
      }
      LineWriter& Add(std::string_view value) {
        text += ' ';
        text += value;
        return *this;
      }
      LineWriter& Add(int value) {
        return Add(std::to_string(value));
      }
      LineWriter& Add(float value) {
        return Add(ToText(value));
      }
      LineWriter& Add(const math::Vector3& value) {
        return Add(value.x).Add(value.y).Add(value.z);
      }
      std::string Finish() {
        return text + '\n';
      }

    private:
      std::string text;
    };

    void WriteSection(LineWriter& out, std::string_view keyword,
                      const CrossSection& section) {
      out.Line(keyword);
      for (std::size_t i = 0; i < CrossSection::CORNERS; ++i) {
        out.Add(section.x.at(i)).Add(section.y.at(i));
      }
    }

    void WritePlace(LineWriter& out, std::string_view keyword,
                    const RoadPlace& place) {
      out.Line(keyword)
          .Add(place.segment)
          .Add(place.along)
          .Add(place.lane)
          .Add(place.across)
          .Add(place.height);
    }

    // Takes a line's values one by one, each as the type asked for.
    class LineReader {
    public:
      LineReader(TextLines& lines, std::string_view keyword, std::size_t count)
          : lines(&lines), values(lines.Expect(keyword, count)) {}

      std::string_view Word() {
        return values.at(next++);
      }
      int Int() {
        return lines->ToInt(Word());
      }
      bool Flag() {
        const int value = Int();
        if (value != 0 && value != 1) {
          lines->Fail("a yes or no must be 1 or 0");
        }
        return value == 1;
      }
      float Float() {
        return lines->ToFloat(Word());
      }
      // Braces run these left to right, as the values stand.
      math::Vector3 Vector() {
        return {.x = Float(), .y = Float(), .z = Float()};
      }

    private:
      TextLines* lines;
      std::vector<std::string_view> values;
      std::size_t next = 0;
    };

    int ReadCount(TextLines& lines, std::string_view keyword) {
      const int count = LineReader(lines, keyword, 1).Int();
      if (count < 0 || count > MAX_PARTS) {
        lines.Fail("a count out of range");
      }
      return count;
    }

    CrossSection ReadSection(TextLines& lines, std::string_view keyword) {
      LineReader in(lines, keyword, 2 * CrossSection::CORNERS);
      CrossSection section;
      for (std::size_t i = 0; i < CrossSection::CORNERS; ++i) {
        section.x.at(i) = in.Float();
        section.y.at(i) = in.Float();
      }
      return section;
    }

    RoadPlace ReadPlace(TextLines& lines, std::string_view keyword) {
      LineReader in(lines, keyword, 5);
      return {
          .segment = in.Int(),
          .along = in.Float(),
          .lane = in.Int(),
          .across = in.Float(),
          .height = in.Float(),
      };
    }

    RoadKind ToRoadKind(const TextLines& lines, int number) {
      if (number < 0 || number > static_cast<int>(RoadKind::GAP)) {
        lines.Fail("an unknown kind of road");
      }
      return static_cast<RoadKind>(number);
    }

    CourseSegment ReadSegment(TextLines& lines) {
      CourseSegment segment;
      LineReader road(lines, "segment", 4);
      segment.kind = ToRoadKind(lines, road.Int());
      segment.length = road.Int();
      segment.startsDifferent = road.Flag();
      segment.endsDifferent = road.Flag();
      LineReader start(lines, "start", 4);
      segment.start = start.Vector();
      segment.startBank = start.Float();
      LineReader control(lines, "control", 4);
      segment.control = control.Vector();
      segment.controlBank = control.Float();
      segment.startSection = ReadSection(lines, "start-section");
      segment.endSection = ReadSection(lines, "end-section");
      LineReader surfaces(lines, "surfaces", CrossSection::CORNERS);
      for (int& surface : segment.surfaces) {
        surface = surfaces.Int();
      }
      return segment;
    }

    ZoneKind ToZoneKind(const TextLines& lines, std::string_view name) {
      for (std::size_t i = 0; i < ZONE_NAMES.size(); ++i) {
        if (ZONE_NAMES.at(i) == name) {
          return static_cast<ZoneKind>(i);
        }
      }
      lines.Fail("an unknown kind of zone");
    }

    TrackZone ReadZone(TextLines& lines) {
      LineReader in(lines, "zone", 6);
      TrackZone zone{
          .kind = ToZoneKind(lines, in.Word()),
          .segment = in.Int(),
          .begin = in.Float(),
          .end = in.Float(),
          .left = in.Float(),
          .right = in.Float(),
      };
      if (zone.kind == ZoneKind::RAMP) {
        zone.flight.ticks = LineReader(lines, "flight-ticks", 1).Float();
        zone.flight.control = ReadPlace(lines, "flight-control");
        zone.flight.landing = ReadPlace(lines, "flight-landing");
      }
      return zone;
    }

  }  // namespace

  std::string WriteCourse(const Course& course) {
    LineWriter out;
    out.Line("laps").Add(course.laps);
    out.Line("base-time").Add(ToText(course.baseTime));
    out.Line("player-start").Add(course.playerStart);
    out.Line("rival-time").Add(course.rivalTime);
    out.Line("scenery-set").Add(course.scenerySet);
    out.Line("music").Add(course.music);
    out.Line("camera").Add(course.camera);

    out.Line("\n# kind, length, starts different, ends different");
    out.Line("segments").Add(static_cast<int>(course.segments.size()));
    for (const CourseSegment& segment : course.segments) {
      out.Line("segment")
          .Add(static_cast<int>(segment.kind))
          .Add(segment.length)
          .Add(static_cast<int>(segment.startsDifferent))
          .Add(static_cast<int>(segment.endsDifferent));
      out.Line("  start").Add(segment.start).Add(segment.startBank);
      out.Line("  control").Add(segment.control).Add(segment.controlBank);
      WriteSection(out, "  start-section", segment.startSection);
      WriteSection(out, "  end-section", segment.endSection);
      out.Line("  surfaces");
      for (const int surface : segment.surfaces) {
        out.Add(surface);
      }
    }

    out.Line("\n# kind, segment, begin, end, left, right");
    out.Line("zones").Add(static_cast<int>(course.zones.size()));
    for (const TrackZone& zone : course.zones) {
      out.Line("zone")
          .Add(ZONE_NAMES.at(static_cast<std::size_t>(zone.kind)))
          .Add(zone.segment)
          .Add(zone.begin)
          .Add(zone.end)
          .Add(zone.left)
          .Add(zone.right);
      if (zone.kind == ZoneKind::RAMP) {
        out.Line("  flight-ticks").Add(zone.flight.ticks);
        WritePlace(out, "  flight-control", zone.flight.control);
        WritePlace(out, "  flight-landing", zone.flight.landing);
      }
    }

    out.Line("\n# model, position, follows the slope, spin, height, scale");
    out.Line("gates").Add(static_cast<int>(course.gates.size()));
    for (const Gate& gate : course.gates) {
      out.Line("gate")
          .Add(gate.model)
          .Add(gate.position)
          .Add(static_cast<int>(gate.followsSlope))
          .Add(gate.spin)
          .Add(gate.height)
          .Add(gate.scale);
    }

    out.Line("\n# model, position, sideways, turn, scale");
    out.Line("buildings").Add(static_cast<int>(course.buildings.size()));
    for (const Building& building : course.buildings) {
      out.Line("building")
          .Add(building.model)
          .Add(building.position)
          .Add(building.sideways)
          .Add(building.turn)
          .Add(building.scale);
    }
    // Without this line the file was cut short.
    out.Line("end");
    return std::string(HEADER) + out.Finish();
  }

  Course ReadCourse(std::string_view text, std::string_view fileName) {
    // The races have six.
    constexpr int MUSICS = 6;
    TextLines lines(text, fileName);
    Course course;
    course.laps = LineReader(lines, "laps", 1).Int();
    course.baseTime = lines.ToDouble(LineReader(lines, "base-time", 1).Word());
    course.playerStart = LineReader(lines, "player-start", 1).Float();
    course.rivalTime = LineReader(lines, "rival-time", 1).Float();
    course.scenerySet = LineReader(lines, "scenery-set", 1).Int();
    course.music = LineReader(lines, "music", 1).Int();
    if (course.music < 0 || course.music >= MUSICS) {
      lines.Fail("an unknown piece of music");
    }
    course.camera = LineReader(lines, "camera", 1).Int();

    for (int left = ReadCount(lines, "segments"); left > 0; --left) {
      course.segments.push_back(ReadSegment(lines));
    }
    for (int left = ReadCount(lines, "zones"); left > 0; --left) {
      course.zones.push_back(ReadZone(lines));
    }
    for (int left = ReadCount(lines, "gates"); left > 0; --left) {
      LineReader in(lines, "gate", 8);
      course.gates.push_back({
          .model = in.Int(),
          .position = in.Float(),
          .followsSlope = in.Flag(),
          .spin = in.Float(),
          .height = in.Float(),
          .scale = in.Vector(),
      });
    }
    for (int left = ReadCount(lines, "buildings"); left > 0; --left) {
      LineReader in(lines, "building", 7);
      course.buildings.push_back({
          .model = in.Int(),
          .position = in.Float(),
          .sideways = in.Float(),
          .turn = in.Float(),
          .scale = in.Vector(),
      });
    }
    lines.Expect("end", 0);
    if (lines.Next()) {
      lines.Fail("something follows the end");
    }
    return course;
  }

  std::string CourseFileName(int stage, int course) {
    return std::format("courses/{}-{}.txt", stage + 1, course + 1);
  }

}  // namespace ace::assets
