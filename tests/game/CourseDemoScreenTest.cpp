#include "MadeCourse.hpp"
#include "game/CourseDemoScreen.hpp"

#include <catch2/catch_test_macros.hpp>

using ace::game::Control;
using ace::game::Controls;
using ace::game::Course;
using ace::game::CourseDemoScreen;

TEST_CASE("the course demo's car drives itself round the course") {
  const Course course = ace::tests::WideRing();
  CourseDemoScreen demo(course);
  Controls controls;
  const auto start = demo.PictureOfCar(1.0f).machine.position;
  int laps = 0;
  int lastLap = demo.PlayersCar().State().lap;
  // Left alone, and with a key that only makes it lean.
  for (int tick = 0; tick < 1500; ++tick) {
    controls.Advance(tick < 700 ? ace::game::ControlSet{}
                                : ace::game::ControlSet{Control::LEFT});
    REQUIRE(!demo.Advance(course, controls));
    REQUIRE(demo.PlayersCar().State().isOnCourse);
    laps += demo.PlayersCar().State().lap > lastLap ? 1 : 0;
    lastLap = demo.PlayersCar().State().lap;
  }
  CHECK(laps >= 3);
  CHECK(demo.PlayersCar().State().drivesItself);
  CHECK(demo.PlayersCar().State().steering < 0.0f);
  CHECK(Length(demo.PictureOfCar(1.0f).machine.position - start) > 100.0f);
  // The camera follows it.
  CHECK(Length(demo.Camera().Now().position -
               demo.PlayersCar().State().pose.position) < 400.0f);
}
