#include "PlayerFiles.hpp"
#include "assets/CourseFile.hpp"
#include "assets/DataError.hpp"
#include "assets/extractor/CourseAddresses.hpp"
#include "assets/extractor/CourseReader.hpp"
#include "assets/extractor/Installer.hpp"

#include <catch2/catch_test_macros.hpp>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <format>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using ace::assets::Bytes;
using ace::assets::DataError;
using ace::assets::ReadCourse;
using ace::assets::WriteCourse;
using ace::assets::extractor::CourseReader;
using ace::assets::extractor::Installer;
using ace::assets::extractor::ProgramMemory;
using ace::game::Course;

using namespace ace::assets::extractor::course_addresses;

namespace {

  constexpr int STAGES = ace::game::STAGES;
  constexpr int COURSES = ace::game::COURSES_PER_STAGE;

  const CourseReader& Reader() {
    static const CourseReader READER(
        Installer(ace::tests::LocalFile(ace::tests::INSTALLER))
            .ReadFile("AceSpeeder_window.exe"));
    return READER;
  }

}  // namespace

// The dumps are the running original's memory during a race on each course
// (local, analysis/phase2/courses): gCourseData, then gTrackZones.
TEST_CASE("every track equals the one in the running original") {
  constexpr std::uint32_t TRACK_SIZE = 0x1A30;
  constexpr std::uint32_t ZONES_SIZE = 0x600;

  for (int stage = 0; stage < STAGES; ++stage) {
    for (int number = 0; number < COURSES; ++number) {
      const std::string name =
          std::format("course_{}_{}.bin", stage + 1, number + 1);
      CAPTURE(name);
      const std::vector<std::uint8_t> dump =
          ace::tests::LocalFile("analysis/phase2/courses/" + name);
      REQUIRE(dump.size() >= TRACK_SIZE + ZONES_SIZE);

      const ProgramMemory ours = Reader().RunTrack(stage, number);
      ProgramMemory original = ours;
      for (std::uint32_t i = 0; i < TRACK_SIZE; ++i) {
        original.Write(LAST_SEGMENT + i, dump.at(i));
      }
      for (std::uint32_t i = 0; i < ZONES_SIZE; ++i) {
        original.Write(ZONE_COUNT + i, dump.at(TRACK_SIZE + i));
      }
      // The race's set-up turned the base time into the time limit.
      original.Write(BASE_TIME, original.Read<double>(BASE_TIME) / 1.5);

      CHECK(CourseReader::ReadTrack(ours) == CourseReader::ReadTrack(original));

      // Every byte written, seen as a word that is not zero, is the same,
      // but for five values worked out from memory nobody had written.
      const auto last =
          static_cast<std::uint32_t>(ours.Read<std::int16_t>(LAST_SEGMENT));
      const std::uint32_t beyond = 4 * (last + 2);
      const std::set<std::uint32_t> leftovers{
          START_X + beyond,    START_Y + beyond,    START_Z + beyond,
          START_BANK + beyond, LENGTH + beyond - 4,
      };
      const auto countDifferent = [&](std::uint32_t from, std::uint32_t size) {
        int different = 0;
        for (std::uint32_t at = from; at < from + size; at += 4) {
          const auto word = ours.Read<std::uint32_t>(at);
          if (word != 0 && word != original.Read<std::uint32_t>(at) &&
              !leftovers.contains(at)) {
            ++different;
          }
        }
        return different;
      };
      // Pairs of 16-bit values at the end of a list share a word with
      // leftovers, so only the 32-bit arrays are compared this way.
      CHECK(countDifferent(START_X, KIND - START_X) == 0);
      CHECK(countDifferent(LENGTH, STARTS_DIFFERENT - LENGTH) == 0);
      CHECK(countDifferent(PLAYER_START, 8) == 0);
      CHECK(countDifferent(BASE_TIME, 8) == 0);
      CHECK(countDifferent(ZONE_SEGMENT, ZONE_KIND - ZONE_SEGMENT) == 0);
    }
  }
}

// Each line: stage, course, the function called and its arguments, recorded
// by running the original's code in a CPU emulator (local).
TEST_CASE("the scenery is what the original's code asks for") {
  std::istringstream calls(ace::assets::ReadTextFile(
      ace::tests::LocalPath("analysis/phase2/courses/scenery_calls.txt")));

  std::vector<Course> courses;
  courses.reserve(std::size_t{STAGES} * COURSES);
  for (int i = 0; i < STAGES * COURSES; ++i) {
    courses.push_back(Reader().Read(i / COURSES, i % COURSES));
  }
  std::vector<std::size_t> gates(courses.size());
  std::vector<std::size_t> buildings(courses.size());

  std::size_t stage = 0;
  std::size_t number = 0;
  std::string function;
  std::string hex;
  while (calls >> stage >> number >> function >> hex) {
    CAPTURE(stage, number, function, hex);
    // Bytes as they lie in memory: each word's lowest byte comes first.
    std::vector<std::uint32_t> words(hex.size() / 8);
    for (std::size_t i = 0; i < hex.size() / 2; ++i) {
      const auto byte = static_cast<std::uint32_t>(
          std::stoul(hex.substr(2 * i, 2), nullptr, 16));
      words.at(i / 4) |= byte << 8 * (i % 4);
    }
    const auto real = [&words](std::size_t i) {
      return std::bit_cast<float>(words.at(i));
    };
    const std::size_t index = stage * COURSES + number;
    const Course& course = courses.at(index);
    if (function == std::format("{:x}", ADD_GATE)) {
      const auto& gate = course.gates.at(gates.at(index)++);
      CHECK(gate.model == static_cast<std::int16_t>(words.at(0)));
      CHECK(gate.position == real(1));
      CHECK(gate.followsSlope == ((words.at(2) & 0xFFFFU) == 1));
      CHECK(gate.spin == real(3));
      CHECK(gate.scale == ace::math::Vector3{real(4), real(5), real(6)});
      CHECK(gate.height == real(7));
    } else {
      const auto& building = course.buildings.at(buildings.at(index)++);
      CHECK(building.model == static_cast<std::int16_t>(words.at(0)));
      CHECK(building.position == real(1));
      CHECK(building.sideways == real(2));
      CHECK(building.turn == real(3));
      CHECK(building.scale == ace::math::Vector3{real(4), real(5), real(6)});
    }
  }
  std::size_t gateCount = 0;
  std::size_t buildingCount = 0;
  for (std::size_t i = 0; i < courses.size(); ++i) {
    CHECK(gates.at(i) == courses.at(i).gates.size());
    CHECK(buildings.at(i) == courses.at(i).buildings.size());
    gateCount += gates.at(i);
    buildingCount += buildings.at(i);
  }
  CHECK(gateCount == 92);
  CHECK(buildingCount == 507);
}

TEST_CASE("every course makes sense and survives its file unchanged") {
  for (int stage = 0; stage < STAGES; ++stage) {
    for (int number = 0; number < COURSES; ++number) {
      CAPTURE(stage, number);
      const Course course = Reader().Read(stage, number);
      const std::string text = WriteCourse(course);
      CHECK(ReadCourse(text, "course") == course);

      CHECK(course.laps > 0);
      CHECK(course.baseTime > 0.0);
      const auto& segments = course.segments;
      REQUIRE(segments.size() >= 3);
      // The loop closes, and each segment starts halfway between its
      // control point and the one before.
      CHECK(segments.front().start == segments.back().start);
      for (std::size_t i = 1; i < segments.size(); ++i) {
        CHECK(segments.at(i).start.x ==
              static_cast<float>((double{segments.at(i - 1).control.x} +
                                  segments.at(i).control.x) *
                                 0.5));
      }
      for (const auto& zone : course.zones) {
        CHECK(zone.begin < zone.end);
        CHECK(zone.left < zone.right);
        CHECK(zone.segment >= 0);
        CHECK(static_cast<std::size_t>(zone.segment) + 1 < segments.size());
        CHECK((zone.flight.ticks > 0.0f) ==
              (zone.kind == ace::game::ZoneKind::RAMP));
      }
      for (const auto& building : course.buildings) {
        CHECK(building.model >= 0);
        CHECK(building.model <= 4);
      }
      for (const auto& gate : course.gates) {
        CHECK(gate.model >= 0);
        CHECK(gate.model <= 2);
      }
    }
  }
}

TEST_CASE("there is no seventh stage or course") {
  // Skips the test without the player's copy.
  const CourseReader& reader = Reader();
  CHECK_THROWS_AS(reader.Read(STAGES, 0), DataError);
  CHECK_THROWS_AS(reader.Read(0, COURSES), DataError);
  CHECK_THROWS_AS(reader.Read(-1, 0), DataError);
}
