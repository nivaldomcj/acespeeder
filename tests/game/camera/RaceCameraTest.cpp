// What the camera does in a race, phase after phase. How closely it goes as
// the original's is in CameraReferenceTest.cpp.
#include "game/MadeCourse.hpp"
#include "game/MadeRace.hpp"
#include "game/course/Road.hpp"
#include "game/screens/RaceScreen.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using ace::game::Control;
using ace::game::ControlSet;
using ace::game::Course;
using ace::game::Motion;
using ace::game::RaceMode;
using ace::game::RaceScreen;
using ace::game::Replay;
using ace::game::RoadKind;
using ace::math::Pose;
using ace::math::Vector3;
using ace::tests::Race;
using Catch::Matchers::WithinAbs;
using Phase = ace::game::RaceScreen::Phase;
using EndingStep = ace::game::RaceScreen::EndingStep;

namespace {

  Pose CarOf(const Race& race) {
    return race.Screen().PlayersCar().State().pose;
  }

  Pose CameraOf(const Race& race) {
    return race.Screen().Camera().Now();
  }

  float DistanceOf(const Race& race) {
    return Length(CameraOf(race).position - CarOf(race).position);
  }

  // Whether the pictures after the last tick show the camera at its new
  // place at once, not gliding there.
  bool HasCut(const Race& race) {
    const Motion& camera = race.Screen().Camera();
    return camera.At(0.0f) == camera.Now();
  }

  // How far off the middle of the picture a point is, in radians.
  float AngleTo(const Pose& camera, const Vector3& point) {
    const Vector3 seen = ToLocal(point - camera.position, camera.orientation);
    return std::acos(std::min(seen.z / Length(seen), 1.0f));
  }

  // What a camera that sways by hand can be off the car.
  constexpr float SWAY = 0.5f;

  Course OneLap(RoadKind kind = RoadKind::LOW_WALLS) {
    Course course = ace::tests::StraightCourse(kind);
    course.laps = 1;
    return course;
  }

  // A straight whose fly-by lasts as long as on the game's own courses, so
  // that the camera has come down by then.
  Course LongFlyBy() {
    Course course = ace::tests::StraightCourse(RoadKind::LOW_WALLS, 26'000.0f);
    course.laps = 1;
    return course;
  }

}  // namespace

TEST_CASE("the camera comes down to the car in the fly-by") {
  const int camera = GENERATE(0, 1);
  Course course = LongFlyBy();
  course.camera = camera;
  Race race(course);
  race.Tick();
  // From high above on most courses, from beside the car on a few.
  const float above = CameraOf(race).position.y - CarOf(race).position.y;
  CHECK_THAT(above, WithinAbs(camera == 0 ? 5000.0f : 200.0f, 1.0f));
  CHECK(AngleTo(CameraOf(race), CarOf(race).position) < 0.1f);
  float last = DistanceOf(race);
  float longestStep = 0.0f;
  while (race.Screen().IsFlyingBy()) {
    race.Tick();
    longestStep = std::max(longestStep, std::abs(DistanceOf(race) - last));
    last = DistanceOf(race);
  }
  CHECK(longestStep < 50.0f);
  // From there the player's camera goes on without a jump.
  const Pose before = CameraOf(race);
  CHECK(DistanceOf(race) < 105.0f);
  race.Tick();
  CHECK(!HasCut(race));
  CHECK(Length(CameraOf(race).position - before.position) < 100.0f);
  CHECK(Dot(CameraOf(race).orientation.forward, before.orientation.forward) >
        0.99f);
}

TEST_CASE("a view picked in the fly-by shows in the race") {
  Race race(LongFlyBy());
  race.Press(Control::VIEW_4);
  race.FlyBy();
  CHECK(DistanceOf(race) < 105.0f);
  race.Hold({}, 60);
  CHECK(DistanceOf(race) > 290.0f);
}

TEST_CASE("the camera circles the car under the results") {
  Race race(OneLap());
  race.DriveToTheEnd();
  REQUIRE(race.Screen().CurrentPhase() == Phase::RESULTS);
  race.Tick();
  CHECK(HasCut(race));
  CHECK_THAT(DistanceOf(race), WithinAbs(std::hypot(200.0f, 100.0f), 1.0f));
  const Pose first = CameraOf(race);
  race.Tick();
  CHECK(!HasCut(race));
  while (race.Screen().CurrentPhase() != Phase::CLOSING) {
    race.Tick();
    CHECK(AngleTo(CameraOf(race), CarOf(race).position) < SWAY);
  }
  // No cut to what closes them.
  race.Tick();
  CHECK(!HasCut(race));
  CHECK(Length(CameraOf(race).position - first.position) > 100.0f);
}

TEST_CASE("leaving the pause and a time out have cameras of their own") {
  const bool isLeft = GENERATE(true, false);
  Course course = OneLap();
  course.baseTime = 2.0;
  Race race(course);
  race.FlyBy();
  if (isLeft) {
    race.Press(Control::BACK);
    const Pose paused = CameraOf(race);
    race.Press(Control::RIGHT);
    // It stands still in the pause.
    CHECK(CameraOf(race) == paused);
    CHECK(HasCut(race));
    race.Tick({Control::BUTTON});
    REQUIRE(race.Screen().CurrentPhase() == Phase::LEAVING);
  } else {
    race.Through(Phase::RACE);
    REQUIRE(race.Screen().FailureOf() == RaceScreen::Failure::TIME_OUT);
  }
  race.Tick();
  CHECK(HasCut(race));
  race.Tick();
  CHECK(!HasCut(race));
  for (int i = 0; i < 100; ++i) {
    race.Tick();
    CHECK(AngleTo(CameraOf(race), CarOf(race).position) < SWAY);
  }
}

TEST_CASE("the camera looks after a falling car, then circles it") {
  Course course = OneLap();
  ace::tests::SetKind(course.segments.front(), RoadKind::GAP);
  Race race(course);
  race.FlyBy();
  race.Through(Phase::RACE);
  REQUIRE(race.Screen().FailureOf() == RaceScreen::Failure::FELL_OFF);
  // The road is 1,000 up: so long as the car is above 500 the camera stays.
  const Vector3 from = CameraOf(race).position;
  int stayed = 0;
  while (CarOf(race).position.y > 500.0f) {
    race.Tick();
    if (CarOf(race).position.y > 500.0f) {
      CHECK(CameraOf(race).position == from);
      CHECK(AngleTo(CameraOf(race), CarOf(race).position) < 0.01f);
      ++stayed;
    }
  }
  CHECK(stayed > 5);
  CHECK(HasCut(race));
  CHECK(CameraOf(race).position.y < 301.0f);
  while (!race.IsOver()) {
    race.Tick();
    CHECK(CameraOf(race).position.y > 99.0f);
    CHECK(AngleTo(CameraOf(race), CarOf(race).position) < 0.8f);
  }
}

TEST_CASE("the game over goes to the start sign") {
  Course course = OneLap();
  course.baseTime = 1.0;
  Race race(course, {.retries = 0});
  race.FlyBy();
  race.Through(Phase::RACE);
  race.Through(Phase::FAILURE);
  REQUIRE(race.Screen().CurrentPhase() == Phase::GAME_OVER);
  race.Hold({}, 100);
  const Vector3 sign = PositionInWorld(
      course, ace::game::PlaceOnRoad(0.0f, ace::game::ROAD_MIDDLE, 180.0f));
  const float distance = Length(CameraOf(race).position - sign);
  CHECK(distance > 100.0f);
  CHECK(distance < 180.0f);
  CHECK(AngleTo(CameraOf(race), sign) < 0.3f);
}

TEST_CASE("a replay is seen in shots, whatever the player presses") {
  Course course = ace::tests::WideRing();
  course.laps = 3;
  // Not a good race, but a long one: the car drives on when it ends.
  Replay replay;
  for (int tick = 0; tick < 900; ++tick) {
    const ControlSet held = ace::tests::AroundTheRing(tick);
    replay.ticks.push_back({
        .button = true,
        .right = held.Has(Control::RIGHT),
    });
  }
  Race left(course, {.mode = RaceMode::REPLAY}, 1, replay);
  Race pressed(course, {.mode = RaceMode::REPLAY}, 1, replay);
  Race other(course, {.mode = RaceMode::REPLAY}, 2, replay);
  for (Race* race : {&left, &pressed, &other}) {
    race->FlyBy();
  }
  int cuts = 0;
  int differences = 0;
  while (left.Screen().CurrentPhase() == Phase::RACE) {
    const int tick = left.Screen().RaceTicks();
    left.Tick();
    pressed.Tick(tick % 50 == 0 ? ControlSet{Control::VIEW_4} : ControlSet{});
    other.Tick();
    cuts += HasCut(left) ? 1 : 0;
    differences += CameraOf(left) == CameraOf(other) ? 0 : 1;
    CHECK(CameraOf(left) == CameraOf(pressed));
    CHECK(AngleTo(CameraOf(left), CarOf(left).position) < SWAY);
  }
  CHECK(cuts > 4);
  CHECK(cuts < 40);
  // Picked anew each time it is watched.
  CHECK(differences > 100);
}

TEST_CASE("a paused replay keeps its shot") {
  const Course course = OneLap();
  Race race(course, {.mode = RaceMode::REPLAY}, 1,
            ace::tests::DrivenOn(course));
  race.FlyBy();
  race.Hold({}, 30);
  race.Press(Control::BUTTON);
  REQUIRE(race.Screen().CurrentPhase() == Phase::PAUSE);
  const Pose paused = CameraOf(race);
  race.Hold({}, 50);
  CHECK(CameraOf(race) == paused);
}

TEST_CASE("without power the camera begins its circle again as it closes") {
  Course course = ace::tests::StraightCourse(RoadKind::HIGH_WALLS);
  course.laps = 100;
  // Into the wall until the power is gone.
  Race race(course, {.power = 1.0f});
  race.FlyBy();
  race.Through(Phase::RACE, {Control::BUTTON, Control::LEFT});
  REQUIRE(race.Screen().FailureOf() == RaceScreen::Failure::POWER_DOWN);
  race.Tick();
  const Vector3 first = CameraOf(race).position;
  race.Through(EndingStep::WORD);
  race.Through(EndingStep::WAITING);
  REQUIRE(race.Screen().CurrentEndingStep() == EndingStep::CLOSING);
  CHECK(Length(CameraOf(race).position - first) > 100.0f);
  race.Tick();
  CHECK(HasCut(race));
  CHECK(Length(CameraOf(race).position - first) < 1.0f);
  race.Tick();
  CHECK(!HasCut(race));
}
