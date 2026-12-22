#include "PlayerFiles.hpp"
#include "assets/extractor/Installer.hpp"
#include "assets/extractor/program/CourseAddresses.hpp"
#include "assets/extractor/program/CourseReader.hpp"
#include "assets/extractor/program/Edition.hpp"
#include "assets/files/DataError.hpp"
#include "assets/formats/CourseFile.hpp"

#include <catch2/catch_test_macros.hpp>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <format>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using ace::assets::Bytes;
using ace::assets::DataError;
using ace::assets::ReadCourse;
using ace::assets::WriteCourse;
using ace::assets::extractor::CourseReader;
using ace::assets::extractor::Edition;
using ace::assets::extractor::Installer;
using ace::assets::extractor::ProgramMemory;
using ace::game::Course;

using namespace ace::assets::extractor::course_addresses;

namespace {

  // One of the two games: its program, how many courses it has, and what
  // its own code made of them (local).
  struct Game {
    Edition edition = Edition::ORIGINAL;
    std::string_view installer;
    int stages = 0;
    int courses = 0;
    // What the stages are called in our references: the remix's follow on
    // from the original's.
    int firstStage = 0;
    std::string_view references;
    int gates = 0;
    int buildings = 0;

    [[nodiscard]] CourseReader Reader() const {
      const Installer files(ace::tests::LocalFile(installer), edition);
      return CourseReader(files.ReadFile("AceSpeeder_window.exe"), edition);
    }
  };

  constexpr Game ORIGINAL{
      .edition = Edition::ORIGINAL,
      .installer = ace::tests::INSTALLER,
      .stages = 6,
      .courses = 6,
      .firstStage = 0,
      .references = "analysis/phase2/courses/",
      .gates = 92,
      .buildings = 507,
  };
  constexpr Game REMIX{
      .edition = Edition::REMIX,
      .installer = ace::tests::REMIX_INSTALLER,
      .stages = 3,
      .courses = 4,
      .firstStage = 6,
      .references = "analysis/remix/courses/",
      .gates = 45,
      .buildings = 156,
  };

  // Compares every track with the memory of the game itself, gCourseData
  // and then gTrackZones.
  void CompareTracks(const Game& game) {
    constexpr std::uint32_t TRACK_SIZE = 0x1A30;
    constexpr std::uint32_t ZONES_SIZE = 0x600;
    const CourseReader reader = game.Reader();
    const std::uint32_t lower = DataLower(game.edition);

    for (int stage = 0; stage < game.stages; ++stage) {
      for (int number = 0; number < game.courses; ++number) {
        const std::string name = std::format(
            "course_{}_{}.bin", game.firstStage + stage + 1, number + 1);
        CAPTURE(name);
        const std::vector<std::uint8_t> dump =
            ace::tests::LocalFile(std::format("{}{}", game.references, name));
        REQUIRE(dump.size() >= TRACK_SIZE + ZONES_SIZE);

        const ProgramMemory ours = reader.RunTrack(stage, number);
        ProgramMemory original = ours;
        for (std::uint32_t i = 0; i < TRACK_SIZE; ++i) {
          original.Write(LAST_SEGMENT - lower + i, dump.at(i));
        }
        for (std::uint32_t i = 0; i < ZONES_SIZE; ++i) {
          original.Write(ZONE_COUNT - lower + i, dump.at(TRACK_SIZE + i));
        }
        if (game.edition == Edition::ORIGINAL) {
          // Recorded in a race, whose set-up turned the base time into the
          // time limit.
          original.Write(BASE_TIME, original.Read<double>(BASE_TIME) / 1.5);
        }

        CHECK(reader.ReadTrack(ours) == reader.ReadTrack(original));

        // Every byte written, seen as a word that is not zero, is the same,
        // but for five values worked out from memory nobody had written.
        const auto last = static_cast<std::uint32_t>(
            ours.Read<std::int16_t>(LAST_SEGMENT - lower));
        const std::uint32_t beyond = 4 * (last + 2);
        const std::set<std::uint32_t> leftovers{
            START_X + beyond,    START_Y + beyond,    START_Z + beyond,
            START_BANK + beyond, LENGTH + beyond - 4,
        };
        const auto countDifferent = [&](std::uint32_t from,
                                        std::uint32_t size) {
          int different = 0;
          for (std::uint32_t at = from; at < from + size; at += 4) {
            const auto word = ours.Read<std::uint32_t>(at - lower);
            if (word != 0 && word != original.Read<std::uint32_t>(at - lower) &&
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

  // Each line: stage, course, the function called, by its address in the
  // original, and its arguments, recorded by running the game's code in a
  // CPU emulator.
  void CompareScenery(const Game& game) {
    std::istringstream calls(ace::assets::ReadTextFile(ace::tests::LocalPath(
        std::format("{}scenery_calls.txt", game.references))));

    const CourseReader reader = game.Reader();
    std::vector<Course> courses;
    for (int stage = 0; stage < game.stages; ++stage) {
      for (int number = 0; number < game.courses; ++number) {
        courses.push_back(reader.Read(stage, number));
      }
    }
    std::vector<std::size_t> gates(courses.size());
    std::vector<std::size_t> buildings(courses.size());

    const std::string gateName =
        std::format("{:x}", CodeOf(Edition::ORIGINAL).addGate);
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
      const std::size_t index =
          (stage - static_cast<std::size_t>(game.firstStage)) *
              static_cast<std::size_t>(game.courses) +
          number;
      const Course& course = courses.at(index);
      if (function == gateName) {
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
    int gateCount = 0;
    int buildingCount = 0;
    for (std::size_t i = 0; i < courses.size(); ++i) {
      CHECK(gates.at(i) == courses.at(i).gates.size());
      CHECK(buildings.at(i) == courses.at(i).buildings.size());
      gateCount += static_cast<int>(gates.at(i));
      buildingCount += static_cast<int>(buildings.at(i));
    }
    CHECK(gateCount == game.gates);
    CHECK(buildingCount == game.buildings);
  }

  void CheckCourses(const Game& game) {
    const CourseReader reader = game.Reader();
    for (int stage = 0; stage < game.stages; ++stage) {
      for (int number = 0; number < game.courses; ++number) {
        CAPTURE(stage, number);
        const Course course = reader.Read(stage, number);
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

}  // namespace

// The dumps are the running original's memory during a race on each course.
TEST_CASE("every track equals the one in the running original") {
  CompareTracks(ORIGINAL);
}

// The dumps come from the remix's own code in a CPU emulator.
TEST_CASE("every track of the remix equals the one its own code builds") {
  CompareTracks(REMIX);
}

TEST_CASE("the scenery is what the original's code asks for") {
  CompareScenery(ORIGINAL);
}

TEST_CASE("the remix's scenery is what its own code asks for") {
  CompareScenery(REMIX);
}

TEST_CASE("every course makes sense and survives its file unchanged") {
  CheckCourses(ORIGINAL);
}

TEST_CASE("so does every course of the remix") {
  CheckCourses(REMIX);
}

TEST_CASE("there is no seventh stage or course") {
  // Skips the test without the player's copy.
  const CourseReader reader = ORIGINAL.Reader();
  CHECK_THROWS_AS(reader.Read(6, 0), DataError);
  CHECK_THROWS_AS(reader.Read(0, 6), DataError);
  CHECK_THROWS_AS(reader.Read(-1, 0), DataError);
}

TEST_CASE("the remix has three stages of four courses") {
  const CourseReader reader = REMIX.Reader();
  CHECK_THROWS_AS(reader.Read(3, 0), DataError);
  CHECK_THROWS_AS(reader.Read(0, 4), DataError);
}
