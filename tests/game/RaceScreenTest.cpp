#include "GamePlayer.hpp"
#include "MadeCourse.hpp"
#include "game/RaceScreen.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <optional>

using ace::game::Control;
using ace::game::Controls;
using ace::game::ControlSet;
using ace::game::Course;
using ace::game::RaceMode;
using ace::game::RaceScreen;
using ace::game::RaceSetup;
using ace::game::RoadKind;
using Catch::Matchers::WithinAbs;
using End = ace::game::RaceScreen::End;

namespace {

  // A race on a course, and how it ended.
  class Race {
  public:
    explicit Race(const Course& course, const RaceSetup& setup = {})
        : course(course), screen(course, setup) {}

    // Holds these controls until the race is over, or for so many ticks.
    void Hold(const ControlSet& held, int most = 10'000) {
      for (int i = 0; i < most && !end; ++i) {
        controls.Advance(held);
        end = screen.Advance(course, controls);
      }
    }

    [[nodiscard]] std::optional<End> HowItEnded() const {
      return end;
    }

    [[nodiscard]] const RaceScreen& Screen() const {
      return screen;
    }

  private:
    Course course;
    RaceScreen screen;
    Controls controls;
    std::optional<End> end;
  };

}  // namespace

TEST_CASE("a race starts at full speed in the middle of the start line") {
  const Race race(ace::tests::RingCourse(), {.machine = 3, .power = 70.0f});
  const auto& car = race.Screen().PlayersCar().State();
  CHECK(car.machine == 3);
  CHECK(car.power == 70.0f);
  CHECK(car.lap == 1);
  CHECK(car.place.segment == 0);
  CHECK(car.place.across == 0.5f);
  CHECK_THAT(Length(car.velocity), WithinAbs(30.0f, 0.001f));
}

TEST_CASE("the last lap ends a race, not the button") {
  Course course = ace::tests::WideRing();
  course.laps = 2;
  Race race(course);
  for (int tick = 0; !race.HowItEnded(); ++tick) {
    REQUIRE(tick < 2000);
    race.Hold(ace::tests::AroundTheRing(tick), 1);
  }
  CHECK(race.HowItEnded() == End::FINISHED);
  CHECK(race.Screen().Ticks() > 500);
  CHECK(race.Screen().PlayersCar().State().lap == 3);
}

TEST_CASE("when the time is up the button does nothing, then the race fails") {
  Course course = ace::tests::StraightCourse();
  course.laps = 100;
  // A limit of 9 seconds: 273 ticks.
  course.baseTime = 6.0;
  Race race(course);
  race.Hold({Control::BUTTON}, 272);
  CHECK(race.Screen().PlayersCar().Push() == 1.0f);
  race.Hold({Control::BUTTON}, 45);
  CHECK(race.Screen().PlayersCar().Push() == 0.0f);
  CHECK(!race.HowItEnded().has_value());
  race.Hold({Control::BUTTON});
  CHECK(race.HowItEnded() == End::FAILED);
  // The clock shows 2 seconds more than the limit, 11.022, in tick 335.
  CHECK(race.Screen().Ticks() == 335);
}

TEST_CASE("going back quits a race") {
  Race race(ace::tests::RingCourse());
  race.Hold({}, 10);
  race.Hold({Control::BACK});
  CHECK(race.HowItEnded() == End::QUIT);
  CHECK(race.Screen().Ticks() == 11);
}

TEST_CASE("a car that falls off fails once it lies on the ground") {
  Course course = ace::tests::StraightCourse(RoadKind::GAP);
  Race race(course);
  while (race.Screen().PlayersCar().State().isOnCourse) {
    REQUIRE(race.Screen().Ticks() < 200);
    race.Hold({}, 1);
  }
  CHECK(!race.HowItEnded().has_value());
  // The camera stays behind while the car goes down, without its shadow.
  const auto camera = race.Screen().Camera().Now();
  const auto before = race.Screen().PictureOfCar(1.0f);
  race.Hold({}, 10);
  CHECK(race.Screen().Camera().Now() == camera);
  const auto after = race.Screen().PictureOfCar(1.0f);
  CHECK(after.machine.position.y < before.machine.position.y - 50.0f);
  CHECK(!after.shadow.has_value());

  race.Hold({});
  CHECK(race.HowItEnded() == End::FAILED);
  CHECK(race.Screen().PlayersCar().State().pose.position.y == 0.0f);
}

TEST_CASE("a replay rides along until a key ends it") {
  const RaceSetup setup{.mode = RaceMode::REPLAY};
  Race race(ace::tests::RingCourse(), setup);
  const auto start = race.Screen().PictureOfCar(1.0f).machine.position;
  race.Hold({}, 20);
  const auto later = race.Screen().PictureOfCar(1.0f).machine.position;
  CHECK(Length(later - start) > 500.0f);
  race.Hold({Control::BUTTON});
  CHECK(race.HowItEnded() == End::QUIT);
}
