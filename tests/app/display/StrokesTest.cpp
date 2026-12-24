#include "app/display/Strokes.hpp"

#include <catch2/catch_test_macros.hpp>

using ace::app::CoverAt;
using ace::app::DistanceTo;
using ace::app::Stroke;

TEST_CASE("a line is as far away as its nearest point") {
  constexpr Stroke LINE{.from = {.x = 1, .y = 1}, .to = {.x = 5, .y = 1}};
  CHECK(DistanceTo(LINE, {.x = 3, .y = 1}) == 0.0f);
  CHECK(DistanceTo(LINE, {.x = 3, .y = 4}) == 3.0f);
  // Past its ends.
  CHECK(DistanceTo(LINE, {.x = 8, .y = 5}) == 5.0f);
  CHECK(DistanceTo(LINE, {.x = -2, .y = 1}) == 3.0f);
  // One that goes straight up in the world is a point from above.
  constexpr Stroke POINT{.from = {.x = 1, .y = 1}, .to = {.x = 1, .y = 1}};
  CHECK(DistanceTo(POINT, {.x = 4, .y = 5}) == 5.0f);
  CHECK(DistanceTo(POINT, {.x = 1, .y = 1}) == 0.0f);
}

TEST_CASE("an edge is smooth over one pixel") {
  CHECK(CoverAt(-3.0f) == 1.0f);
  CHECK(CoverAt(-0.5f) == 1.0f);
  CHECK(CoverAt(0.0f) == 0.5f);
  CHECK(CoverAt(0.25f) == 0.25f);
  CHECK(CoverAt(0.5f) == 0.0f);
  CHECK(CoverAt(9.0f) == 0.0f);
}
