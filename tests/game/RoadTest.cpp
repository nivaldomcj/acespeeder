#include "Differences.hpp"
#include "MadeCourse.hpp"
#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "game/Road.hpp"

#include <catch2/catch_test_macros.hpp>

#include <bit>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

using ace::game::Course;
using ace::game::PlaceOnRoad;
using ace::game::PositionInWorld;
using ace::game::ROAD_MIDDLE;
using ace::game::RoadOrientation;
using ace::game::RoadPlace;
using ace::game::UprightOrientation;
using ace::math::Orientation;
using ace::math::Vector3;
using ace::tests::Apart;
using ace::tests::Worst;

TEST_CASE("a place on the road is a segment, a lane and the rest") {
  CHECK(PlaceOnRoad(2.25f, 3.5f, 10.0f) == RoadPlace{.segment = 2,
                                                     .along = 0.25f,
                                                     .lane = 3,
                                                     .across = 0.5f,
                                                     .height = 10.0f});
}

TEST_CASE("following the road goes around the loop") {
  const Course course = ace::tests::RingCourse();
  const float next = ace::game::AlongRoad(course, 2.5f, 20.0f);
  const auto middleAt = [&](float position) {
    return PositionInWorld(course, PlaceOnRoad(position, ROAD_MIDDLE, 0.0f));
  };
  CHECK(next > 2.5f);
  CHECK(std::abs(Length(middleAt(next) - middleAt(2.5f)) - 20.0f) < 0.5f);
  CHECK(ace::game::AlongRoad(course, 2.5f, 0.0f) == 2.5f);
  const float around = ace::game::AlongRoad(course, 3.999f, 20.0f);
  CHECK(around < 0.1f);
}

TEST_CASE("the road runs through its segments' ends and leans in between") {
  const Course course = ace::tests::RingCourse();
  const auto middleAt = [&](float position, float height) {
    return PositionInWorld(course, PlaceOnRoad(position, ROAD_MIDDLE, height));
  };
  CHECK(Length(middleAt(0.0f, 0.0f) - Vector3{.x = -1000.0f}) < 0.001f);
  CHECK(Length(middleAt(1.0f, 7.0f) - Vector3{.y = 7.0f, .z = 1000.0f}) <
        0.001f);
  // Half way, a quarter of each end and half of the control point.
  CHECK(Length(middleAt(0.5f, 0.0f) -
               Vector3{.x = -750.0f, .y = 200.0f, .z = 750.0f}) < 0.001f);

  // Where it is level, it runs along the ring's side: the left edge is
  // outside, with the top of its wall 50 up.
  const RoadPlace edge = PlaceOnRoad(2.0f, 0.0f, 0.0f);
  CHECK(Length(PositionInWorld(course, edge) -
               Vector3{.x = 1150.0f, .y = 50.0f}) < 0.001f);

  const RoadPlace hump = PlaceOnRoad(0.5f, ROAD_MIDDLE, 0.0f);
  const Orientation road = RoadOrientation(course, hump);
  // Half of the control point's 60 degrees: up leans 30 to the left.
  CHECK(std::abs(Dot(road.up, {.y = 1.0f}) - 0.8660254f) < 1.0e-5f);
  CHECK(std::abs(road.right.y - 0.5f) < 1.0e-5f);
  const Orientation upright = UprightOrientation(course, hump);
  CHECK(Apart(upright, {.right = {.x = 0.70710678f, .z = -0.70710678f},
                        .forward = {.x = 0.70710678f, .z = 0.70710678f}}) <
        1.0e-5f);
}

TEST_CASE("the game's roads lie where the original puts them") {
  // Made by the original's own functions (analysis/phase2/tracer).
  const std::string samples = ace::assets::ReadTextFile(
      ace::tests::LocalPath("analysis/phase2/courses/road_samples.txt"));
  const std::vector<Course> courses = ace::tests::PlayerCourses();

  std::istringstream lines(samples);
  std::size_t count = 0;
  float farthest = 0.0f;
  float mostTurned = 0.0f;
  for (std::size_t number = 0; lines >> std::dec >> number; ++count) {
    const Course& course = courses.at(number);
    const auto next = [&] {
      std::uint32_t bits = 0;
      lines >> std::hex >> bits;
      return std::bit_cast<float>(bits);
    };
    const auto vector = [&] {
      const float x = next();
      const float y = next();
      const float z = next();
      return Vector3{.x = x, .y = y, .z = z};
    };
    const auto orientation = [&] {
      const Vector3 right = vector();
      const Vector3 up = vector();
      const Vector3 forward = vector();
      return Orientation{.right = right, .up = up, .forward = forward};
    };
    const float position = next();
    const float across = next();
    const float height = next();
    const RoadPlace place = PlaceOnRoad(position, across, height);
    farthest = Worst({
        farthest,
        Length(PositionInWorld(course, place) - vector()),
    });
    mostTurned = Worst({
        mostTurned,
        Apart(RoadOrientation(course, place), orientation()),
    });
    mostTurned = Worst({
        mostTurned,
        Apart(UprightOrientation(course, place), orientation()),
    });
  }
  CHECK(count == 2160);
  INFO("farthest " << farthest << ", most turned " << mostTurned);
  // Courses are up to 20,000 units across; a machine is about 40 long.
  CHECK(farthest < 0.02f);
  CHECK(mostTurned < 0.00001f);
}
