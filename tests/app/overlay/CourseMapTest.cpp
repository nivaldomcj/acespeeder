#include "PlayerCourses.hpp"
#include "app/overlay/CourseMap.hpp"
#include "game/MadeCourse.hpp"
#include "game/course/Road.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <vector>

using ace::app::CourseMap;
using ace::app::Point;
using ace::app::Stroke;
using ace::game::Course;
using Catch::Approx;

namespace {

  // How far a point of the map is from the nearest of the road.
  float FromRoad(const CourseMap& map, const Point& point) {
    float nearest = std::numeric_limits<float>::max();
    for (std::size_t i = 1; i < map.Road().size(); ++i) {
      const Stroke piece{.from = map.Road().at(i - 1), .to = map.Road().at(i)};
      nearest = std::min(nearest, DistanceTo(piece, point));
    }
    return nearest;
  }

  void CheckAt(const Point& point, float x, float y) {
    CHECK(point.x == Approx(x).margin(1e-4));
    CHECK(point.y == Approx(y).margin(1e-4));
  }

}  // namespace

TEST_CASE("the map shows the course from above, as it lies in the world") {
  constexpr float RADIUS = 1000.0f;
  constexpr float FIRST = CourseMap::EDGE;
  constexpr float LAST = 1.0f - CourseMap::EDGE;
  const CourseMap map(ace::tests::RingCourse(RADIUS));
  // Its places in the order they are driven, clockwise: x goes to the right
  // and z up.
  const std::vector<Point>& road = map.Road();
  REQUIRE(!road.empty());
  REQUIRE(road.size() % 4 == 0);
  const std::size_t quarter = road.size() / 4;
  CheckAt(road.front(), FIRST, 0.5f);
  CheckAt(road.at(quarter), 0.5f, FIRST);
  CheckAt(road.at(2 * quarter), LAST, 0.5f);
  CheckAt(road.at(3 * quarter), 0.5f, LAST);
  CheckAt(road.back(), FIRST, 0.5f);
  // Anything else in the world has its place too, however high it is.
  CheckAt(map.At({}), 0.5f, 0.5f);
  CheckAt(map.At({.x = -RADIUS, .y = 5000.0f}), FIRST, 0.5f);
}

TEST_CASE("a course much longer than wide keeps its shape") {
  const CourseMap map(ace::tests::StraightCourse());
  CheckAt(map.Road().front(), 0.5f, 1.0f - CourseMap::EDGE);
  CheckAt(map.Road().back(), 0.5f, CourseMap::EDGE);
  for (const Point& point : map.Road()) {
    CHECK(point.x == Approx(0.5f));
  }
}

TEST_CASE("a course without a road has an empty map") {
  const CourseMap map{Course{}};
  CHECK(map.Road().empty());
  CheckAt(map.At({.x = 300.0f}), 0.5f, 0.5f);
}

TEST_CASE("every course of the game fits on its map") {
  for (const Course& course : ace::tests::AllCourses()) {
    if (course.segments.empty()) {
      continue;
    }
    const CourseMap map(course);
    const std::vector<Point>& road = map.Road();
    // No road goes straight up, where the game can't tell which way is right.
    CHECK(std::ranges::all_of(road, [](const Point& point) {
      return std::isfinite(point.x) && std::isfinite(point.y);
    }));
    // It is closed.
    CheckAt(road.back(), road.front().x, road.front().y);
    // As large as there is room, and nowhere outside.
    const auto [left, right] = std::ranges::minmax(road, {}, &Point::x);
    const auto [top, bottom] = std::ranges::minmax(road, {}, &Point::y);
    constexpr float SLACK = 1e-4f;
    CHECK(left.x > CourseMap::EDGE - SLACK);
    CHECK(right.x < 1.0f - CourseMap::EDGE + SLACK);
    CHECK(top.y > CourseMap::EDGE - SLACK);
    CHECK(bottom.y < 1.0f - CourseMap::EDGE + SLACK);
    CHECK(std::max(right.x - left.x, bottom.y - top.y) ==
          Approx(1.0f - 2.0f * CourseMap::EDGE));
    // What drives in the middle of the road is on its line: less than a
    // pixel beside it on a map 400 high.
    float farthest = 0.0f;
    constexpr int STEPS = 11;
    const auto segments = static_cast<int>(std::ssize(course.segments)) - 1;
    for (int step = 0; step < segments * STEPS; ++step) {
      const auto place = ace::game::PlaceOnRoad(
          static_cast<float>(step) / static_cast<float>(STEPS),
          ace::game::ROAD_MIDDLE, 0.0f);
      farthest = std::max(
          farthest, FromRoad(map, map.At(PositionInWorld(course, place))));
    }
    CHECK(farthest < 0.0025f);
  }
}
