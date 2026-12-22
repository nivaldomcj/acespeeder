#include "Replaced.hpp"
#include "assets/files/DataError.hpp"
#include "assets/files/TextLines.hpp"
#include "assets/formats/CourseFile.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>

using ace::assets::DataError;
using ace::assets::ReadCourse;
using ace::assets::TextLines;
using ace::assets::ToText;
using ace::assets::WriteCourse;
using ace::game::Course;
using ace::tests::Replaced;
using Catch::Matchers::ContainsSubstring;

namespace {

  // A course of our own with one of everything.
  Course SmallCourse() {
    Course course{
        .laps = 3,
        .baseTime = 61.7,
        .playerStart = 1.25f,
        .rivalTime = 80.0f,
        .scenerySet = 2,
        .music = 4,
        .camera = 1,
    };
    for (int i = 0; i < 2; ++i) {
      const auto number = static_cast<float>(i);
      course.segments.push_back({
          .start = {.x = 0.1f, .y = -2.0e-7f, .z = 1.0e9f + number},
          .control = {.x = 1.0f / 3.0f, .y = -0.0f, .z = 5.0f},
          .startBank = 0.2f,
          .controlBank = -0.7f,
          .length = 21,
          .kind = ace::game::RoadKind::KERBS,
          .surfaces = {0, 1, 2, 3, 4, 5, 6, 10},
          .startsDifferent = true,
      });
      course.segments.back().startSection.x.fill(-300.5f);
      course.segments.back().endSection.y.fill(0.3f);
    }
    course.zones.push_back({
        .kind = ace::game::ZoneKind::JUMP,
        .segment = 1,
        .begin = 0.48f,
        .end = 1.1f,
        .left = 0.2f,
        .right = 0.8f,
    });
    course.zones.push_back({
        .kind = ace::game::ZoneKind::RAMP,
        .flight =
            {
                .ticks = 45.0f,
                .control =
                    {
                        .segment = 1,
                        .along = 0.5f,
                        .lane = 3,
                        .across = 0.5f,
                        .height = 100.0f,
                    },
                .landing = {.segment = 2},
            },
    });
    course.gates.push_back({
        .model = 2,
        .position = 3.4f,
        .followsSlope = true,
        .spin = -0.02f,
        .scale = {.x = 1.0f, .y = 2.0f, .z = 3.0f},
    });
    course.buildings.push_back({
        .model = 5,
        .position = 0.1f,
        .sideways = -1200.0f,
        .turn = 0.6f,
        .scale = {.x = 6.0f, .y = 7.0f, .z = 8.0f},
    });
    return course;
  }

}  // namespace

TEST_CASE("a course reads back as it was written") {
  const Course course = SmallCourse();
  const std::string text = WriteCourse(course);
  CHECK(ReadCourse(text, "small") == course);
  // Windows line ends and added comments change nothing.
  std::string windows = "# a note\r\n\r\n";
  for (const char c : text) {
    windows += c == '\n' ? "\r\n" : std::string(1, c);
  }
  CHECK(ReadCourse(windows, "small") == course);
}

TEST_CASE("a damaged course is refused, with the place") {
  const std::string text = WriteCourse(SmallCourse());
  // Cut after any line but the last, it is refused.
  for (std::size_t end = text.find('\n'); end + 1 < text.size();
       end = text.find('\n', end + 1)) {
    CHECK_THROWS_AS(ReadCourse(text.substr(0, end), "cut"), DataError);
  }
  CHECK_THROWS_WITH(ReadCourse(Replaced(text, "laps 3", "laps x"), "c.txt"),
                    ContainsSubstring("c.txt, line 3"));
  CHECK_THROWS_AS(ReadCourse(Replaced(text, "laps 3", "laps 3 4"), "c"),
                  DataError);
  CHECK_THROWS_AS(ReadCourse(Replaced(text, "laps 3", "laps 3.5"), "c"),
                  DataError);
  CHECK_THROWS_AS(ReadCourse(Replaced(text, "1.25", "nan"), "c"), DataError);
  CHECK_THROWS_AS(ReadCourse(Replaced(text, "1.25", "0x10"), "c"), DataError);
  CHECK_THROWS_AS(ReadCourse(Replaced(text, "1.25", "1.25.1"), "c"), DataError);
  CHECK_THROWS_AS(ReadCourse(Replaced(text, "zone jump", "zone hop"), "c"),
                  DataError);
  CHECK_THROWS_WITH(ReadCourse(Replaced(text, "segment 4 ", "segment 7 "), "c"),
                    ContainsSubstring("an unknown kind of road"));
  CHECK_THROWS_AS(ReadCourse(Replaced(text, "gates 1", "gates -1"), "c"),
                  DataError);
  for (const char* const music : {"music -1", "music 6"}) {
    CHECK_THROWS_WITH(ReadCourse(Replaced(text, "music 4", music), "c"),
                      ContainsSubstring("an unknown piece of music"));
  }
  CHECK_THROWS_AS(ReadCourse(text + "more\n", "c"), DataError);
}

TEST_CASE("numbers survive as text, bit for bit") {
  const TextLines lines("", "numbers");
  const auto same = [&lines](float value) {
    return std::bit_cast<std::uint32_t>(lines.ToFloat(ToText(value))) ==
           std::bit_cast<std::uint32_t>(value);
  };
  // Every 65,537th float, small to large, but for infinities and NaNs.
  int wrong = 0;
  for (std::uint64_t bits = 0; bits <= 0xFFFFFFFFU; bits += 0x10001U) {
    const auto value = std::bit_cast<float>(static_cast<std::uint32_t>(bits));
    if (std::isfinite(value) && !same(value)) {
      ++wrong;
    }
  }
  CHECK(wrong == 0);
  CHECK(same(-0.0f));
  CHECK(same(std::numeric_limits<float>::denorm_min()));
  CHECK(same(std::numeric_limits<float>::max()));
  CHECK(ToText(0.1f) == "0.1");
  CHECK(lines.ToDouble(ToText(1.0 / 3.0)) == 1.0 / 3.0);
}
