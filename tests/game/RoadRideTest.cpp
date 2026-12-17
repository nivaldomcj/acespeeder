#include "MadeCourse.hpp"
#include "PlayerCourses.hpp"
#include "game/RoadRide.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>

using ace::game::Control;
using ace::game::Controls;
using ace::game::Course;
using ace::game::Motion;
using ace::game::RoadRide;
using Catch::Matchers::WithinRel;

namespace {

  // How far it moved in the last tick.
  float LastStep(const Motion& motion) {
    return Length(motion.Now().position - motion.At(0.0f).position);
  }

  float ViewDistance(const RoadRide& ride) {
    return Length(ride.Camera().Now().position - ride.Machine().Now().position);
  }

}  // namespace

TEST_CASE("the ride goes around the course at a steady speed") {
  const Course course = ace::tests::RingCourse();
  RoadRide ride(course);
  CHECK(LastStep(ride.Machine()) == 0.0f);
  const ace::math::Vector3 start = ride.Machine().Now().position;
  float farthest = 0.0f;
  // Once around and on: the ring is some 6,600 units long.
  for (int tick = 0; tick < 200; ++tick) {
    ride.Advance(course, {});
    CHECK_THAT(LastStep(ride.Machine()), WithinRel(45.8, 0.1));
    farthest =
        std::max(farthest, Length(ride.Machine().Now().position - start));
  }
  CHECK(farthest > 1900.0f);
}

TEST_CASE("the ride jumps only where a course's road does") {
  for (const Course& course : ace::tests::PlayerCourses()) {
    const bool isWhole = std::ranges::none_of(
        course.segments,
        [](const auto& segment) { return segment.startsDifferent; });
    RoadRide ride(course);
    for (int tick = 0; tick < 2000; ++tick) {
      const ace::math::Vector3 before = ride.Machine().Now().position;
      ride.Advance(course, {});
      const float step = Length(ride.Machine().Now().position - before);
      if (step > 70.0f) {
        REQUIRE(!isWhole);
        // No picture shows it on the way.
        REQUIRE(LastStep(ride.Machine()) == 0.0f);
        REQUIRE(LastStep(ride.Camera()) == 0.0f);
      }
    }
  }
}

TEST_CASE("a new view takes effect at once") {
  const Course course = ace::tests::RingCourse();
  RoadRide ride(course);
  Controls controls;
  controls.Advance({});
  ride.Advance(course, controls);
  CHECK_THAT(ViewDistance(ride), WithinRel(100.0, 0.001));
  CHECK(LastStep(ride.Camera()) > 0.0f);

  controls.Advance({Control::VIEW_4});
  ride.Advance(course, controls);
  CHECK_THAT(ViewDistance(ride), WithinRel(300.0, 0.001));
  // The camera jumps: no picture shows it on the way. The machine doesn't.
  CHECK(LastStep(ride.Camera()) == 0.0f);
  CHECK(LastStep(ride.Machine()) > 0.0f);

  // Held, the key does nothing more.
  controls.Advance({Control::VIEW_4});
  ride.Advance(course, controls);
  CHECK(LastStep(ride.Camera()) > 0.0f);
}
