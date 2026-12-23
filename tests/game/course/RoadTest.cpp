#include "Differences.hpp"
#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "game/MadeCourse.hpp"
#include "game/course/Road.hpp"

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
  // outside, with the top of its wall 20 up and 60 further out.
  const RoadPlace wall = PlaceOnRoad(2.0f, 2.0f, 0.0f);
  CHECK(Length(PositionInWorld(course, wall) -
               Vector3{.x = 1210.0f, .y = 20.0f}) < 0.001f);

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

TEST_CASE("the road goes on to its nearer side, with its walls") {
  Course course = ace::tests::RingCourse();
  const auto roomAt = [&](float across) {
    return ace::game::RoomBeside(course, PlaceOnRoad(1.5f, across, 0.0f));
  };
  // It is 300 wide between walls that take up 60 on each side.
  CHECK(std::abs(roomAt(3.5f) - 210.0f) < 0.01f);
  CHECK(std::abs(roomAt(3.1f) - 90.0f) < 0.01f);
  CHECK(std::abs(roomAt(3.9f) - 90.0f) < 0.01f);
  // Without walls it ends at once.
  ace::tests::SetKind(course.segments.at(1), ace::game::RoadKind::SLAB);
  CHECK(std::abs(roomAt(3.5f) - 150.0f) < 0.01f);
  CHECK(std::abs(roomAt(3.1f) - 30.0f) < 0.01f);
  // Half way to an outline twice as wide.
  for (float& x : course.segments.at(1).endSection.x) {
    x *= 2.0f;
  }
  CHECK(std::abs(roomAt(3.5f) - 225.0f) < 0.01f);
}

TEST_CASE("a move in the world is a move along, across and above the road") {
  const Course course = ace::tests::StraightCourse();
  const RoadPlace from = PlaceOnRoad(1.2f, 3.5f, 20.0f);
  const RoadPlace to =
      Moved(course, from, {.x = 30.0f, .y = 5.0f, .z = 100.0f});
  CHECK(to.segment == 1);
  CHECK(std::abs(to.along - 0.21f) < 1.0e-5f);
  CHECK(std::abs(to.across - 0.6f) < 1.0e-5f);
  CHECK(std::abs(to.height - 25.0f) < 1.0e-5f);

  // In a bend it goes along the road there, and stays in its segment.
  const Course ring = ace::tests::RingCourse();
  const RoadPlace last = PlaceOnRoad(1.99f, 3.5f, 20.0f);
  const RoadPlace past = Moved(ring, last, {.z = -60.0f});
  CHECK(past.segment == 1);
  CHECK(past.along > 1.0f);
}

TEST_CASE("a place goes over into the next segment and back") {
  Course course = ace::tests::StraightCourse();
  // The second segment is half as wide, and lies 100 higher.
  for (float& x : course.segments.at(1).startSection.x) {
    x *= 0.5f;
  }
  for (float& y : course.segments.at(1).startSection.y) {
    y += 100.0f;
  }
  const RoadPlace before{
      .along = 1.01f,
      .lane = 3,
      .across = 0.6f,
      .height = 130.0f,
  };
  RoadPlace place = before;
  CHECK(ChangeSegment(course, place) == 0);
  CHECK(place.segment == 1);
  CHECK(std::abs(place.along - 0.01f) < 1.0e-6f);
  // As far from the middle and as high in the world as before.
  CHECK(std::abs(place.across - 0.7f) < 1.0e-6f);
  CHECK(place.height == 30.0f);

  place.along = -0.01f;
  CHECK(ChangeSegment(course, place) == 0);
  CHECK(place.segment == 0);
  CHECK(std::abs(place.across - before.across) < 1.0e-6f);
  CHECK(place.height == before.height);

  // Over the course's start, both ways.
  place = {.segment = 2, .along = 1.0f, .lane = 3, .across = 0.5f};
  place.along = 1.002f;
  CHECK(ChangeSegment(course, place) == 1);
  CHECK(place.segment == 0);
  place.along = -0.002f;
  CHECK(ChangeSegment(course, place) == -1);
  CHECK(place.segment == 2);
  // Anywhere else nothing changes.
  const RoadPlace middle = PlaceOnRoad(1.5f, 3.5f, 20.0f);
  place = middle;
  CHECK(ChangeSegment(course, place) == 0);
  CHECK(place == middle);
}

TEST_CASE("a segment reaches from its middle to its ends") {
  const ace::game::Reach reach =
      ace::game::ReachOf(ace::tests::RingCourse(), 1);
  // Half way along, and a quarter circle's chord away from its ends.
  CHECK(Length(reach.middle - ace::math::Vector3{.x = 750.0f, .z = 750.0f}) <
        0.001f);
  CHECK(std::abs(reach.radius - std::hypot(750.0f, 250.0f)) < 0.001f);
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
