#include "GamePlayer.hpp"
#include "MadeCourse.hpp"
#include "game/Grid.hpp"
#include "game/RaceScreen.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cstdint>
#include <optional>

using ace::game::CARS;
using ace::game::Control;
using ace::game::Controls;
using ace::game::ControlSet;
using ace::game::Course;
using ace::game::RaceMode;
using ace::game::RaceScreen;
using ace::game::RaceSetup;
using ace::game::RoadKind;
using ace::game::SELF_DRIVING_MACHINE;
using Catch::Matchers::WithinAbs;
using End = ace::game::RaceScreen::End;

namespace {

  // A race on a course, and how it ended.
  class Race {
  public:
    explicit Race(const Course& course, const RaceSetup& setup = {},
                  std::uint64_t looks = 1)
        : course(course), screen(course, setup, looks) {}

    // Holds these controls until the race is over, or for so many ticks.
    void Hold(const ControlSet& held, int most = 10'000) {
      for (int i = 0; i < most && !end; ++i) {
        controls.Advance(held);
        end = screen.Advance(course, controls);
      }
    }

    // Holds these until the fly-by is over.
    void FlyBy(const ControlSet& held = {}) {
      while (screen.IsFlyingBy() && !end) {
        REQUIRE(screen.Ticks() < 1000);
        Hold(held, 1);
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

TEST_CASE("in the fly-by all eight drive themselves and the keys do nothing") {
  const RaceSetup setup{.machine = 3, .power = 70.0f};
  Race race(ace::tests::RingCourse(), setup);
  REQUIRE(race.Screen().Cars().size() == CARS);
  for (const auto& car : race.Screen().Cars()) {
    CHECK(car.State().drivesItself);
    CHECK(car.State().machine == SELF_DRIVING_MACHINE);
  }
  Race untouched(ace::tests::RingCourse(), setup);
  race.FlyBy({Control::BUTTON, Control::LEFT});
  untouched.FlyBy();
  CHECK(race.Screen().Ticks() == untouched.Screen().Ticks());
  CHECK(race.Screen().Ticks() > 10);
  for (std::size_t car = 0; car < CARS; ++car) {
    CHECK(race.Screen().Cars().at(car).State() ==
          untouched.Screen().Cars().at(car).State());
  }
  // The race's clock starts only now.
  CHECK(race.Screen().RaceTicks() == 0);
}

TEST_CASE("a race starts at full speed in the middle of the start line") {
  Race race(ace::tests::RingCourse(), {.machine = 3, .power = 70.0f});
  race.FlyBy();
  const auto& car = race.Screen().PlayersCar().State();
  CHECK(!car.drivesItself);
  CHECK(car.machine == 3);
  CHECK(car.power == 70.0f);
  CHECK(car.lap == 1);
  CHECK(car.place.segment == 0);
  CHECK_THAT(Length(car.velocity), WithinAbs(30.0f, 0.001f));
  // The others drive on by themselves, as machine 7.
  for (std::size_t other = 1; other < CARS; ++other) {
    const auto& state = race.Screen().Cars().at(other).State();
    CHECK(state.drivesItself);
    CHECK(state.machine == SELF_DRIVING_MACHINE);
  }
}

TEST_CASE("the last lap ends a race, not the button") {
  Course course = ace::tests::WideRing();
  course.laps = 2;
  Race race(course);
  race.FlyBy();
  for (int tick = 0; !race.HowItEnded(); ++tick) {
    REQUIRE(tick < 2000);
    race.Hold(ace::tests::AroundTheRing(tick), 1);
  }
  CHECK(race.HowItEnded() == End::FINISHED);
  CHECK(race.Screen().RaceTicks() > 500);
  CHECK(race.Screen().PlayersCar().State().lap == 3);
}

TEST_CASE("when the time is up the button does nothing, then the race fails") {
  Course course = ace::tests::StraightCourse();
  course.laps = 100;
  // A limit of 9 seconds: 273 ticks.
  course.baseTime = 6.0;
  Race race(course);
  race.FlyBy();
  race.Hold({Control::BUTTON}, 272);
  CHECK(race.Screen().PlayersCar().Push() == 1.0f);
  race.Hold({Control::BUTTON}, 45);
  CHECK(race.Screen().PlayersCar().Push() == 0.0f);
  CHECK(!race.HowItEnded().has_value());
  race.Hold({Control::BUTTON});
  CHECK(race.HowItEnded() == End::FAILED);
  // The clock shows 2 seconds more than the limit, 11.022, in tick 335.
  CHECK(race.Screen().RaceTicks() == 335);
}

TEST_CASE("going back quits a race, in the fly-by too") {
  Race race(ace::tests::RingCourse());
  race.Hold({}, 10);
  REQUIRE(race.Screen().IsFlyingBy());
  race.Hold({Control::BACK});
  CHECK(race.HowItEnded() == End::QUIT);
  CHECK(race.Screen().Ticks() == 11);
}

TEST_CASE("a car that falls off fails once it lies on the ground") {
  // The road ends at the line: cars that drive themselves get over the gap,
  // the player's doesn't.
  Course course = ace::tests::StraightCourse();
  ace::tests::SetKind(course.segments.front(), RoadKind::GAP);
  Race race(course);
  race.FlyBy();
  while (race.Screen().PlayersCar().State().isOnCourse) {
    REQUIRE(race.Screen().RaceTicks() < 200);
    race.Hold({}, 1);
  }
  CHECK(!race.HowItEnded().has_value());
  // The camera stays behind while the car goes down, without its shadow,
  // and the others wait.
  const auto camera = race.Screen().Camera().Now();
  const auto before = race.Screen().PictureOfCar(1.0f);
  const auto other = race.Screen().Cars().back().State();
  race.Hold({}, 10);
  CHECK(race.Screen().Camera().Now() == camera);
  const auto after = race.Screen().PictureOfCar(1.0f);
  CHECK(after.machine.position.y < before.machine.position.y - 50.0f);
  CHECK(!after.shadow.has_value());
  CHECK(race.Screen().Cars().back().State() == other);
  // Nor are they drawn moving.
  const int last = CARS - 1;
  CHECK(race.Screen().PictureOf(last, 0.0f).machine ==
        race.Screen().PictureOf(last, 1.0f).machine);

  race.Hold({});
  CHECK(race.HowItEnded() == End::FAILED);
  CHECK(race.Screen().PlayersCar().State().pose.position.y == 0.0f);
}

TEST_CASE("in a replay the player's car drives itself until a key ends it") {
  const RaceSetup setup{.mode = RaceMode::REPLAY};
  Race race(ace::tests::RingCourse(), setup);
  race.FlyBy();
  const auto start = race.Screen().PictureOfCar(1.0f).machine.position;
  race.Hold({}, 20);
  CHECK(race.Screen().PlayersCar().State().drivesItself);
  const auto later = race.Screen().PictureOfCar(1.0f).machine.position;
  CHECK(Length(later - start) > 500.0f);
  race.Hold({Control::BUTTON});
  CHECK(race.HowItEnded() == End::QUIT);
}

TEST_CASE("the others' machines are picked anew for every race") {
  const Course course = ace::tests::RingCourse();
  const RaceSetup setup{.machine = 5};
  const Race first(course, setup, 1);
  const Race same(course, setup, 1);
  const Race other(course, setup, 2);
  // The player's is the one chosen.
  CHECK(first.Screen().MachineOf(0) == 5);
  bool isDifferent = false;
  for (int car = 1; car < CARS; ++car) {
    const int machine = first.Screen().MachineOf(car);
    CHECK(machine >= 0);
    CHECK(machine < ace::game::MACHINES);
    CHECK(same.Screen().MachineOf(car) == machine);
    isDifferent = isDifferent || other.Screen().MachineOf(car) != machine;
  }
  CHECK(isDifferent);
}
