#include "game/GamePlayer.hpp"
#include "game/MadeCourse.hpp"
#include "game/MadeRace.hpp"
#include "game/car/Grid.hpp"
#include "game/screens/RaceScreen.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <utility>

using ace::game::CARS;
using ace::game::Control;
using ace::game::Controls;
using ace::game::ControlSet;
using ace::game::Course;
using ace::game::COURSES_PER_STAGE;
using ace::game::CourseSegment;
using ace::game::RaceMode;
using ace::game::RaceScreen;
using ace::game::RaceSetup;
using ace::game::Replay;
using ace::game::RoadKind;
using ace::game::SELF_DRIVING_MACHINE;
using ace::tests::Race;
using Catch::Matchers::WithinAbs;
using Event = ace::game::RaceScreen::Event;
using Phase = ace::game::RaceScreen::Phase;
using Failure = ace::game::RaceScreen::Failure;
using EndingStep = ace::game::RaceScreen::EndingStep;
using ResultStep = ace::game::RaceScreen::ResultStep;
using Word = ace::game::RaceScreen::Word;

namespace {

  // The word on the screen after the last tick, if any.
  std::optional<Word> WordOn(const RaceScreen& screen) {
    const auto message = screen.MessageShown();
    return message ? std::optional(message->word) : std::nullopt;
  }

  // A straight that the player can't finish: it has many laps.
  Course LongStraight() {
    Course course = ace::tests::StraightCourse();
    course.laps = 100;
    return course;
  }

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
  race.FlyBy({Control::BUTTON, Control::LEFT, Control::BRAKE});
  untouched.FlyBy();
  CHECK(race.Screen().Ticks() == untouched.Screen().Ticks());
  CHECK(race.Screen().Ticks() > 10);
  for (std::size_t car = 0; car < CARS; ++car) {
    CHECK(race.Screen().Cars().at(car).State() ==
          untouched.Screen().Cars().at(car).State());
  }
  // The race's clock starts only now.
  CHECK(race.Screen().RaceTicks() == 0);
  CHECK(race.Screen().Clock().Time() == 0.0);
}

TEST_CASE("a race starts at full speed in the middle of the start line") {
  Race race(ace::tests::RingCourse(), {.machine = 3, .power = 70.0f});
  race.FlyBy();
  CHECK(race.Screen().CurrentPhase() == Phase::RACE);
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

TEST_CASE("Start grows in the fly-by and goes in the race's first ticks") {
  Race race(ace::tests::StraightCourse());
  // 100 on the screen's clock: 61 ticks, the first at 0.
  race.Hold({}, 61);
  CHECK(!race.Screen().MessageShown().has_value());
  race.Tick();
  CHECK(WordOn(race.Screen()) == Word::START);
  CHECK_THAT(
      race.Screen().MessageShown().value_or(RaceScreen::Message{}).progress,
      WithinAbs((61 * 1.65 - 100.0) * 0.005, 1.0e-6));
  race.FlyBy();
  // Whole by the flying start, then from 1 to 2, for 24 ticks.
  int shown = 0;
  float last = 1.0f;
  for (int tick = 0; tick < 40; ++tick) {
    race.Tick({Control::BUTTON});
    if (const auto message = race.Screen().MessageShown()) {
      CHECK(message->word == Word::START);
      CHECK(message->progress > last);
      CHECK(message->progress < 2.0f);
      last = message->progress;
      ++shown;
    }
  }
  CHECK(shown == 24);
}

TEST_CASE("the clock counts every race tick but the one that finishes") {
  Course course = ace::tests::StraightCourse();
  course.laps = 2;
  Race race(course);
  race.DriveToTheEnd();
  const auto& clock = race.Screen().Clock();
  CHECK(race.Screen().CurrentPhase() == Phase::RESULTS);
  CHECK(race.Screen().RaceTicks() > 900);
  CHECK_THAT(clock.Time(),
             WithinAbs((race.Screen().RaceTicks() - 1) * 0.033, 1.0e-9));
  CHECK_THAT(clock.LapTime(1) + clock.LapTime(2),
             WithinAbs(clock.Time(), 1.0e-9));
  CHECK(clock.LapTime(3) == 0.0);
  CHECK(race.Screen().BestLap() ==
        std::min(clock.LapTime(1), clock.LapTime(2)));
  // Nobody bumped into it.
  CHECK(race.Screen().PlayersCar().State().power > 80.0f);
}

TEST_CASE("when the time is up the button does nothing, then time is out") {
  Course course = LongStraight();
  // A limit of 9 seconds: 273 ticks.
  course.baseTime = 6.0;
  Race race(course);
  race.FlyBy();
  race.Hold({Control::BUTTON}, 272);
  CHECK(race.Screen().PlayersCar().Push() == 1.0f);
  CHECK(race.Screen().Clock().TimeLeft(course) > 0.0);
  race.Hold({Control::BUTTON}, 45);
  CHECK(race.Screen().PlayersCar().Push() == 0.0f);
  CHECK(race.Screen().CurrentPhase() == Phase::RACE);
  race.Through(Phase::RACE, {Control::BUTTON});
  CHECK(race.Screen().CurrentPhase() == Phase::FAILURE);
  CHECK(race.Screen().FailureOf() == Failure::TIME_OUT);
  // The clock shows 2 seconds more than the limit, 11.022, in tick 335.
  CHECK(race.Screen().RaceTicks() == 335);
  CHECK_THAT(race.Screen().Clock().Time(), WithinAbs(11.055, 1.0e-9));
}

TEST_CASE("a failure shows its word, waits, and the race is run again") {
  Course course = LongStraight();
  course.baseTime = 1.0;
  // Left alone, and with the button as early as it is taken.
  const bool isPressed = GENERATE(false, true);
  CAPTURE(isPressed);
  Race race(course, {.retries = 1});
  race.FlyBy();
  race.Through(Phase::RACE);
  REQUIRE(race.Screen().FailureOf() == Failure::TIME_OUT);
  // Nothing moves.
  const auto car = race.Screen().PlayersCar().State();
  CHECK(race.Through(EndingStep::WORD) == 61);
  CHECK(WordOn(race.Screen()) == Word::TIME_OUT);
  if (isPressed) {
    race.Tick();
    race.Tick({Control::BUTTON});
    CHECK(race.Screen().CurrentEndingStep() == EndingStep::CLOSING);
  } else {
    CHECK(race.Through(EndingStep::WAITING) == 182);
  }
  CHECK(race.Screen().CurrentEndingStep() == EndingStep::CLOSING);
  CHECK(race.Through(EndingStep::CLOSING) == 91);
  CHECK(race.End() == Event::FAILED);
  CHECK(race.Screen().PlayersCar().State() == car);
}

TEST_CASE("the doors open on the race and close in the end") {
  Course course = LongStraight();
  course.baseTime = 1.0;
  Race race(course, {.retries = 0});
  const auto areShown = [&race] {
    return race.Screen().DoorsAhead().AreShown();
  };
  race.Tick();
  CHECK(areShown());
  race.Hold({}, 70);
  CHECK(!areShown());
  SECTION("after a failure and the game over") {
    race.FlyBy();
    race.Through(Phase::RACE);
    race.Through(EndingStep::WORD);
    race.Through(EndingStep::WAITING);
    race.Through(EndingStep::TO_GAME_OVER);
    race.Through(EndingStep::WORD);
    race.Through(EndingStep::WAITING);
    // The word goes first.
    race.Hold({}, 30);
    CHECK(!areShown());
  }
  SECTION("after Return Menu") {
    race.FlyBy();
    race.Press(Control::BACK);
    race.Press(Control::RIGHT);
    race.Tick({Control::BUTTON});
    race.Hold({}, 60);
    CHECK(!areShown());
  }
  while (!race.IsOver()) {
    race.Tick();
  }
  REQUIRE(areShown());
  // Shut, but for a last small bounce.
  const auto halves = race.Screen().DoorsAhead().At(1.0f, {});
  CHECK(halves.front().position.y < 3.0f);
}

TEST_CASE("with no retries left a failure leads to the game over") {
  Course course = LongStraight();
  course.baseTime = 1.0;
  Race race(course, {.retries = 0});
  race.FlyBy();
  race.Through(Phase::RACE);
  race.Through(EndingStep::WORD);
  race.Through(EndingStep::WAITING);
  CHECK(race.Screen().CurrentEndingStep() == EndingStep::TO_GAME_OVER);
  CHECK(race.Through(EndingStep::TO_GAME_OVER) == 31);
  CHECK(race.Screen().CurrentPhase() == Phase::GAME_OVER);
  CHECK(race.Through(EndingStep::WORD) == 61);
  CHECK(WordOn(race.Screen()) == Word::GAME_OVER);
  SECTION("left alone") {
    CHECK(race.Through(EndingStep::WAITING) == 182);
  }
  SECTION("a button already held goes on at once") {
    CHECK(race.Through(EndingStep::WAITING, {Control::BUTTON}) == 2);
  }
  CHECK(race.Through(EndingStep::CLOSING) == 91);
  CHECK(race.End() == Event::GAME_OVER);
}

TEST_CASE("where more than one ending applies, the original's last wins") {
  Course course = ace::tests::StraightCourse();
  // Out of time at once.
  course.baseTime = -10.0;
  RaceSetup setup;
  std::optional<Failure> expected = Failure::TIME_OUT;
  SECTION("time out") {}
  SECTION("power down, with no power left") {
    setup.power = -1.0f;
    expected = Failure::POWER_DOWN;
  }
  SECTION("below height 0, the road being there") {
    setup.power = -1.0f;
    for (CourseSegment& segment : course.segments) {
      segment.start.y = -1000.0f;
      segment.control.y = -1000.0f;
    }
    expected = Failure::BELOW_GROUND;
  }
  SECTION("the finish, all the same") {
    setup.power = -1.0f;
    course.laps = 0;
    expected.reset();
  }
  Race race(course, setup);
  race.FlyBy();
  race.Tick();
  CHECK(race.Screen().RaceTicks() == 1);
  if (expected) {
    CHECK(race.Screen().CurrentPhase() == Phase::FAILURE);
    CHECK(race.Screen().FailureOf() == *expected);
    CHECK(race.Screen().RingAround(1.0f).has_value() ==
          (expected != Failure::TIME_OUT));
  } else {
    CHECK(race.Screen().CurrentPhase() == Phase::RESULTS);
  }
}

TEST_CASE("a car that falls off goes on falling through the failure") {
  // The road ends at the line: cars that drive themselves get over the gap,
  // the player's doesn't.
  Course course = ace::tests::StraightCourse();
  ace::tests::SetKind(course.segments.front(), RoadKind::GAP);
  Race race(course);
  race.FlyBy();
  race.Through(Phase::RACE);
  REQUIRE(race.Screen().CurrentPhase() == Phase::FAILURE);
  CHECK(race.Screen().FailureOf() == Failure::FELL_OFF);
  CHECK(!race.Screen().PlayersCar().State().isOnCourse);
  CHECK(race.Screen().RaceTicks() < 200);
  // The car goes down, without its shadow, and the others wait.
  const auto before = race.Screen().PictureOfCar(1.0f);
  const auto other = race.Screen().Cars().back().State();
  race.Hold({}, 10);
  const auto after = race.Screen().PictureOfCar(1.0f);
  CHECK(after.machine.position.y < before.machine.position.y - 50.0f);
  CHECK(!after.shadow.has_value());
  CHECK(race.Screen().Cars().back().State() == other);
  // Nor are they drawn moving.
  const int last = CARS - 1;
  CHECK(race.Screen().PictureOf(last, 0.0f).machine ==
        race.Screen().PictureOf(last, 1.0f).machine);
  CHECK(WordOn(race.Screen()) == Word::COURSE_OUT);

  // Where it comes down there is a ring, flat on the ground, and smoke.
  CHECK(!race.Screen().RingAround(1.0f).has_value());
  while (race.Screen().PlayersCar().State().pose.position.y > 0.0f) {
    race.Tick();
  }
  race.Tick();
  REQUIRE(race.Screen().CurrentPhase() == Phase::FAILURE);
  const auto ring =
      race.Screen().RingAround(1.0f).value_or(RaceScreen::RingShown{});
  CHECK(ring.progress > 0.0f);
  CHECK(ring.progress < 0.2f);
  CHECK(ring.pose.position.y == 5.0f);
  CHECK(ring.pose.position.x ==
        race.Screen().PlayersCar().State().pose.position.x);
  CHECK(!race.Screen().SmokeOver().Puffs().empty());
  // Only once.
  race.Hold({}, 60);
  CHECK(!race.Screen().RingAround(1.0f).has_value());

  race.Through(Phase::FAILURE);
  CHECK(race.End() == Event::FAILED);
  CHECK(race.Screen().PlayersCar().State().pose.position.y == 0.0f);
}

TEST_CASE("the brake slows the player's car alone, and is recorded") {
  Race race(LongStraight());
  Race coasting(LongStraight());
  race.FlyBy();
  coasting.FlyBy();
  // Up and down are only for the menu.
  race.Tick({Control::DOWN});
  coasting.Tick();
  CHECK(race.Screen().PlayersCar().State() ==
        coasting.Screen().PlayersCar().State());
  race.Hold({Control::BRAKE, Control::BUTTON}, 8);
  coasting.Hold({}, 8);
  CHECK(race.Screen().PlayersCar().Push() <
        coasting.Screen().PlayersCar().Push());
  for (std::size_t car = 1; car < CARS; ++car) {
    CHECK(race.Screen().Cars().at(car).State() ==
          coasting.Screen().Cars().at(car).State());
  }
  const auto& ticks = race.Screen().RaceReplay().ticks;
  REQUIRE(ticks.size() == 9);
  CHECK(ticks.front() == ace::game::CarInput{});
  CHECK(ticks.back() == ace::game::CarInput{.button = true, .brake = true});
}

TEST_CASE("back does nothing in the fly-by and pauses the race") {
  Race race(ace::tests::RingCourse());
  race.Hold({}, 10);
  race.Press(Control::BACK);
  CHECK(race.Screen().IsFlyingBy());
  race.FlyBy();
  race.Hold({Control::BUTTON}, 10);
  const auto car = race.Screen().PlayersCar().State();
  race.Tick({Control::BUTTON, Control::BACK});
  CHECK(race.Screen().CurrentPhase() == Phase::PAUSE);
  CHECK(!race.Screen().IsLeaving());
  // Nothing moves, whatever is held, and the clock stands.
  const double time = race.Screen().Clock().Time();
  race.Hold({Control::BUTTON, Control::BACK}, 100);
  CHECK(race.Screen().PlayersCar().State() == car);
  CHECK(race.Screen().Clock().Time() == time);
  CHECK(race.Screen().CurrentPhase() == Phase::PAUSE);
}

TEST_CASE("a paused race goes on as if it had never stopped") {
  const Course course = ace::tests::WideRing();
  Race once(course);
  Race paused(course);
  once.FlyBy();
  paused.FlyBy();
  const auto drive = [](Race& race, int from, int count) {
    for (int tick = from; tick < from + count; ++tick) {
      race.Tick(ace::tests::AroundTheRing(tick));
    }
  };
  drive(once, 0, 200);
  drive(paused, 0, 50);
  // The tick of the press is lost to the race.
  const bool withBack = GENERATE(true, false);
  paused.Tick({Control::BACK});
  paused.Hold({}, 30);
  // Continue Game is the choice; left and right change it, twice.
  paused.Press(Control::LEFT);
  paused.Press(Control::RIGHT);
  CHECK(!paused.Screen().IsLeaving());
  paused.Tick({withBack ? Control::BACK : Control::BUTTON});
  CHECK(paused.Screen().CurrentPhase() == Phase::RACE);
  drive(paused, 50, 150);
  CHECK(paused.Screen().RaceTicks() == once.Screen().RaceTicks());
  for (std::size_t car = 0; car < CARS; ++car) {
    CHECK(paused.Screen().Cars().at(car).State() ==
          once.Screen().Cars().at(car).State());
  }
  CHECK(paused.Screen().Clock().Time() == once.Screen().Clock().Time());
}

TEST_CASE("a race pauses in every phase while the player is away") {
  const auto [phase, fails] = GENERATE(
      std::pair{Phase::FLY_BY, false}, std::pair{Phase::RACE, false},
      std::pair{Phase::RESULTS, false}, std::pair{Phase::CLOSING, false},
      std::pair{Phase::FAILURE, true}, std::pair{Phase::GAME_OVER, true});
  CAPTURE(static_cast<int>(phase));
  const auto start = [phase, fails] {
    Race race(ace::tests::StraightCourse(),
              {
                  .retries = phase == Phase::GAME_OVER ? 0 : 1,
                  .power = fails ? 1.0f : 100.0f,
              });
    const auto isThere = [&race, phase] {
      return race.Screen().CurrentPhase() == phase;
    };
    while (!isThere()) {
      REQUIRE(race.Screen().Ticks() < 10'000);
      // Along the wall the power soon runs out.
      race.Tick(
          fails ? ControlSet{Control::BUTTON, Control::LEFT}
                : ace::tests::KeepToSide(race.Screen().PlayersCar().State()));
    }
    race.Hold({}, 10);
    REQUIRE(isThere());
    return race;
  };
  const auto stateOf = [](const Race& race) {
    ace::game::Fingerprint fingerprint;
    race.Screen().AddTo(fingerprint);
    return fingerprint.Value();
  };
  Race race = start();
  Race other = start();
  const int ticks = race.Screen().Ticks();
  race.Tick({Control::PAUSE});
  CHECK(race.Screen().CurrentPhase() == Phase::PAUSE);
  CHECK(race.Screen().Ticks() == ticks);
  // It lasts as long as the player is away, and after that too. Nothing
  // moves in it.
  const auto paused = stateOf(race);
  race.Hold({Control::PAUSE}, 500);
  race.Hold({}, 500);
  CHECK(race.Screen().CurrentPhase() == Phase::PAUSE);
  CHECK(stateOf(race) == paused);
  // Then it goes on where it was. The press itself takes a tick, in which the
  // cars stand still.
  race.Tick({Control::BUTTON});
  CHECK(race.Screen().CurrentPhase() == phase);
  CHECK(race.Screen().PlayersCar().State() ==
        other.Screen().PlayersCar().State());
  const int left = phase == Phase::RACE ? 20 : 10'000;
  race.Hold({}, left);
  other.Hold({}, left);
  CHECK(race.End() == other.End());
  CHECK(race.HasTaken() == other.HasTaken());
  CHECK(race.Screen().CurrentPhase() == other.Screen().CurrentPhase());
}

TEST_CASE("the press that ends a pause does nothing else") {
  // A gamepad's Start, which goes back in a pause and pushes the button
  // elsewhere, or the button itself.
  const Control first = GENERATE(Control::BACK, Control::BUTTON);
  const auto goOn = [first](Race& race) {
    race.Press(Control::PAUSE);
    race.Tick({first});
    race.Hold({Control::BUTTON}, 5);
  };
  SECTION("at the results") {
    Race race(ace::tests::StraightCourse());
    race.DriveToTheEnd();
    race.Through(ResultStep::GOAL);
    race.Hold({}, 20);
    REQUIRE(race.Screen().CurrentResultStep() == ResultStep::FIGURES);
    goOn(race);
    CHECK(race.Screen().CurrentResultStep() == ResultStep::FIGURES);
    // Let go, it does what it always does.
    race.Tick();
    race.Tick({Control::BUTTON});
    CHECK(race.Screen().CurrentResultStep() == ResultStep::REPLAY_QUESTION);
  }
  SECTION("at the game over") {
    Race race(ace::tests::StraightCourse(), {.retries = 0, .power = 1.0f});
    race.FlyBy();
    race.Through(Phase::RACE, {Control::BUTTON, Control::LEFT});
    race.Through(Phase::FAILURE);
    race.Through(EndingStep::WORD);
    REQUIRE(race.Screen().CurrentEndingStep() == EndingStep::WAITING);
    goOn(race);
    CHECK(race.Screen().CurrentPhase() == Phase::GAME_OVER);
    CHECK(race.Screen().CurrentEndingStep() == EndingStep::WAITING);
    race.Tick();
    race.Hold({Control::BUTTON}, 2);
    CHECK(race.Screen().CurrentEndingStep() == EndingStep::CLOSING);
  }
  SECTION("but a race is pushed on at once") {
    Race race(ace::tests::StraightCourse());
    race.FlyBy();
    goOn(race);
    CHECK(race.Screen().RaceReplay().ticks.back().button);
  }
}

TEST_CASE("a race is left from a pause without a flash of its doors") {
  Race race(ace::tests::StraightCourse());
  const auto height = [&race](float part) {
    return race.Screen().DoorsAhead().At(part, {}).front().position.y;
  };
  // Half open, or still shut.
  race.Hold({}, GENERATE(1, 25));
  race.Press(Control::PAUSE);
  race.Press(Control::RIGHT);
  race.Tick({Control::BUTTON});
  REQUIRE(race.Screen().CurrentPhase() == Phase::LEAVING);
  float last = height(1.0f);
  const float shut = Race(ace::tests::StraightCourse())
                         .Screen()
                         .DoorsAhead()
                         .At(1.0f, {})
                         .front()
                         .position.y;
  while (!race.IsOver()) {
    CHECK(race.Screen().DoorsAhead().AreShown());
    CHECK_THAT(height(0.0f), WithinAbs(last, 1.0e-4));
    CHECK(height(1.0f) < last + 1.0e-4f);
    last = height(1.0f);
    race.Tick();
  }
  CHECK(last == shut);
  CHECK(race.End() == Event::QUIT);
}

TEST_CASE("the times count of a finished race that is left from its pause") {
  Race race(ace::tests::StraightCourse());
  race.DriveToTheEnd();
  REQUIRE(race.Screen().CurrentPhase() == Phase::RESULTS);
  race.Press(Control::PAUSE);
  race.Press(Control::RIGHT);
  CHECK(!race.HasTaken());
  race.Press(Control::BUTTON);
  CHECK(race.HasTaken());
  CHECK(race.Screen().CurrentPhase() == Phase::LEAVING);
  race.Hold({}, 1000);
  CHECK(race.End() == Event::QUIT);
}

TEST_CASE("a race that isn't finished has no times when it is left") {
  Race race(ace::tests::StraightCourse());
  race.FlyBy();
  race.Press(Control::PAUSE);
  race.Press(Control::RIGHT);
  race.Hold({Control::BUTTON}, 1000);
  CHECK(race.End() == Event::QUIT);
  CHECK(!race.HasTaken());
}

TEST_CASE("Return Menu leaves the race") {
  Race race(ace::tests::RingCourse());
  race.FlyBy();
  race.Press(Control::BACK);
  race.Press(Control::RIGHT);
  CHECK(race.Screen().IsLeaving());
  race.Tick({Control::BUTTON});
  CHECK(race.Screen().CurrentPhase() == Phase::LEAVING);
  CHECK(race.Through(Phase::LEAVING) == 122);
  CHECK(race.End() == Event::QUIT);
}

TEST_CASE("the player's fresh press of the button pauses a replay") {
  Course course = ace::tests::StraightCourse();
  course.laps = 1;
  const RaceSetup setup{.mode = RaceMode::REPLAY, .machine = 3};
  Race race(course, setup, 1, ace::tests::DrivenOn(course, 3));
  // Held since the fly-by, it does nothing.
  race.FlyBy({Control::BUTTON});
  race.Hold({Control::BUTTON}, 20);
  CHECK(race.Screen().CurrentPhase() == Phase::RACE);
  CHECK(!race.Screen().PlayersCar().State().drivesItself);
  CHECK(race.Screen().PlayersCar().State().machine == 3);
  // The replay's own button, held all the while, doesn't pause it.
  race.Hold({}, 20);
  CHECK(race.Screen().CurrentPhase() == Phase::RACE);
  race.Tick({Control::BUTTON});
  CHECK(race.Screen().CurrentPhase() == Phase::PAUSE);
}

TEST_CASE("after the finish the car drives itself under the results") {
  Course course = ace::tests::StraightCourse();
  course.laps = 1;
  Race race(course, {.machine = 4, .power = 60.0f});
  race.DriveToTheEnd();
  CAPTURE(race.Screen().FailureOf(), race.Screen().RaceTicks());
  REQUIRE(race.Screen().CurrentPhase() == Phase::RESULTS);
  const auto& car = race.Screen().PlayersCar().State();
  CHECK(car.drivesItself);
  CHECK(car.machine == 0);
  CHECK(race.Screen().MachineOf(0) == 4);
  CHECK(race.Screen().FinishingPlace() >= 1);
  CHECK(race.Screen().FinishingPlace() <= CARS);
  const auto place = car.place;
  race.Tick();
  CHECK(WordOn(race.Screen()) == Word::GOAL);
  race.Hold({}, 100);
  CHECK(race.Screen().PlayersCar().State().place != place);
}

TEST_CASE("the results last as long as the original's") {
  Course course = ace::tests::StraightCourse();
  course.laps = 1;
  const auto mode = GENERATE(RaceMode::RACING, RaceMode::PRACTICE);
  const bool isLast = GENERATE(false, true);
  CAPTURE(mode, isLast);
  RaceSetup setup{.mode = mode};
  setup.course.course = isLast ? COURSES_PER_STAGE - 1 : 0;
  Race race(course, setup);
  race.DriveToTheEnd();
  CHECK(race.Through(ResultStep::GOAL, {Control::BUTTON}) == 152);
  CHECK(race.Through(ResultStep::FIGURES) == 304);
  CHECK(race.Screen().CurrentResultStep() == ResultStep::REPLAY_QUESTION);
  // Save Replay is the choice; left and right change it.
  CHECK(!race.Screen().IsDeclining());
  race.Press(Control::LEFT);
  CHECK(race.Screen().IsDeclining());
  CHECK(race.Through(ResultStep::REPLAY_QUESTION) == 302);
  if (mode == RaceMode::PRACTICE) {
    CHECK(race.Screen().CurrentResultStep() == ResultStep::TAKEN);
  } else if (isLast) {
    CHECK(race.Through(ResultStep::CONGRATULATION) == 334);
  } else {
    CHECK(race.Through(ResultStep::NEXT_COURSE) == 304);
  }
  CHECK(!race.HasTaken());
  CHECK(race.Through(ResultStep::TAKEN) == 1);
  CHECK(race.HasTaken());
  CHECK(race.Screen().CurrentPhase() == Phase::CLOSING);
  CHECK(race.Through(Phase::CLOSING) == 61);
  CHECK(race.End() == Event::FINISHED);
}

TEST_CASE("the button moves the results on, from their 7th tick") {
  Course course = ace::tests::StraightCourse();
  course.laps = 1;
  const Replay replay = ace::tests::DrivenOn(course);
  Race race(course, {.mode = RaceMode::REPLAY}, 1, replay);
  race.DriveToTheEnd(true);
  race.Through(ResultStep::GOAL);
  // Too early in the 6th.
  race.Hold({}, 5);
  race.Tick({Control::BUTTON});
  race.Tick();
  CHECK(race.Screen().CurrentResultStep() == ResultStep::FIGURES);
  race.Tick({Control::BUTTON});
  // A replay has no question.
  CHECK(race.Screen().CurrentResultStep() == ResultStep::TAKEN);
  // Left alone: 152 + 304 + 1, then 61 (docs/original.md: 457 in all).
  Race alone(course, {.mode = RaceMode::REPLAY}, 1, replay);
  alone.DriveToTheEnd(true);
  CHECK(std::abs(alone.Through(Phase::RESULTS) - 457) <= 2);
  CHECK(!alone.HasSaved());
}

TEST_CASE("the race is saved as the question is left, unless it is declined") {
  Course course = ace::tests::StraightCourse();
  course.laps = 1;
  const bool isDeclined = GENERATE(false, true);
  const bool isLeftAlone = GENERATE(false, true);
  CAPTURE(isDeclined, isLeftAlone);
  Race race(course, {.mode = RaceMode::PRACTICE, .machine = 2});
  race.DriveToTheEnd();
  race.Through(ResultStep::GOAL);
  race.Through(ResultStep::FIGURES);
  REQUIRE(race.Screen().CurrentResultStep() == ResultStep::REPLAY_QUESTION);
  if (isDeclined) {
    race.Press(Control::RIGHT);
  }
  race.Hold({}, 10);
  CHECK(!race.HasSaved());
  if (isLeftAlone) {
    race.Through(ResultStep::REPLAY_QUESTION);
  } else {
    race.Tick({Control::BUTTON});
  }
  CHECK(race.Screen().CurrentResultStep() == ResultStep::TAKEN);
  CHECK(race.HasSaved() == !isDeclined);
  const Replay& replay = race.Screen().RaceReplay();
  CHECK(replay.machine == 2);
  CHECK(replay.seconds == race.Screen().Clock().Time());
  // With the tick of the finish, which the clock leaves out.
  CHECK(static_cast<int>(replay.ticks.size()) == race.Screen().RaceTicks());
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

TEST_CASE("sparks fly where the player's machine hits something") {
  const Course course = ace::tests::RingCourse();
  Race race(course);
  race.FlyBy();
  REQUIRE(race.Screen().SparksOff().Flying().empty());
  // Into the left wall. The same tick, run on a copy of the car, says where
  // it hit: at a wall the sparks may even start on the other side, as the
  // original's do (WallsTest).
  ace::game::CarEvents hit;
  for (int tick = 0; race.Screen().SparksOff().Flying().empty(); ++tick) {
    REQUIRE(tick < 300);
    ace::game::Car copy = race.Screen().PlayersCar();
    hit = copy.Advance(course, {.button = true, .left = true});
    race.Tick({Control::BUTTON, Control::LEFT});
  }
  CHECK(hit.hit == ace::game::WallHit::LEFT);
  const auto& sparks = race.Screen().SparksOff().Flying();
  CHECK(sparks.size() == 4);
  for (const ace::game::Particle& spark : sparks) {
    CHECK(spark.before == hit.sparksFrom);
  }
  CHECK(!race.Screen().RingAround(1.0f).has_value());
  CHECK(race.Screen().SmokeOver().Puffs().empty());
}

TEST_CASE("the player's machine smokes in a race when it is damaged") {
  const Course course = LongStraight();
  const auto puffsWith = [&course](float power) {
    Race race(course, {.power = power});
    race.FlyBy();
    for (int tick = 0; tick < 40; ++tick) {
      race.Tick({Control::BUTTON});
    }
    REQUIRE(race.Screen().CurrentPhase() == Phase::RACE);
    // Only a wreck has the other smoke.
    CHECK(race.Screen().SmokeOver().Puffs().empty());
    return race.Screen().SmokeBehind().Puffs().size();
  };
  CHECK(puffsWith(100.0f) == 0);
  const std::size_t little = puffsWith(80.0f);
  const std::size_t much = puffsWith(20.0f);
  CHECK(little > 0);
  CHECK(much > little);
}

TEST_CASE("a damaged machine smokes on when only its time is up") {
  Course course = LongStraight();
  course.baseTime = 1.0;
  Race race(course, {.power = 20.0f});
  race.FlyBy();
  race.Through(Phase::RACE);
  REQUIRE(race.Screen().FailureOf() == Failure::TIME_OUT);
  for (int tick = 0; tick <= ace::game::DamageSmoke::LIFE; ++tick) {
    race.Tick();
  }
  REQUIRE(race.Screen().CurrentPhase() == Phase::FAILURE);
  CHECK(!race.Screen().SmokeBehind().Puffs().empty());
  CHECK(race.Screen().SmokeOver().Puffs().empty());
}

TEST_CASE("a machine without power has a ring around it, then smoke over it") {
  const Course course = LongStraight();
  Race race(course, {.power = 0.5f});
  race.FlyBy();
  // Bumped or scraping along a wall until nothing is left.
  for (int tick = 0; race.Screen().CurrentPhase() == Phase::RACE; ++tick) {
    REQUIRE(tick < 3000);
    race.Tick({Control::BUTTON, Control::LEFT});
  }
  const RaceScreen& screen = race.Screen();
  REQUIRE(screen.FailureOf() == Failure::POWER_DOWN);
  REQUIRE(screen.RingAround(1.0f).has_value());
  const auto progress = [&screen] {
    return screen.RingAround(1.0f).value_or(RaceScreen::RingShown{}).progress;
  };
  // It grows twice: for 20 ticks, then for 30.
  float last = progress();
  int shrinks = 0;
  int ticks = 1;
  for (; screen.RingAround(1.0f).has_value(); ++ticks) {
    shrinks += progress() < last ? 1 : 0;
    last = progress();
    race.Tick();
  }
  CHECK(shrinks == 1);
  CHECK(std::abs(ticks - 50) <= 1);
  CHECK(!screen.SmokeOver().Puffs().empty());
  CHECK(screen.SmokeBehind().Puffs().empty());
}

TEST_CASE(
    "what a zone does to a machine shows for a while, and not in a pause") {
  Course course = ace::tests::StraightCourse();
  course.zones = {
      {
          .kind = ace::game::ZoneKind::BOOST,
          .segment = 1,
          .begin = 0.0f,
          .end = 0.01f,
          .left = 0.0f,
          .right = 1.0f,
      },
  };
  Race race(course);
  race.FlyBy();
  const RaceScreen& screen = race.Screen();
  for (int tick = 0; !screen.ZoneOn(course, 0, 1.0f); ++tick) {
    REQUIRE(tick < 1000);
    race.Tick({Control::BUTTON});
  }
  const RaceScreen::ZoneShown now =
      screen.ZoneOn(course, 0, 1.0f).value_or(RaceScreen::ZoneShown{});
  CHECK(now.kind == ace::game::ZoneKind::BOOST);
  CHECK(now.progress < 0.2f);
  // Out of the zone, which is 100 units long.
  race.Hold({Control::BUTTON}, 5);
  const auto shown = [&](float part) {
    return screen.ZoneOn(course, 0, part)
        .value_or(RaceScreen::ZoneShown{})
        .progress;
  };
  CHECK(shown(0.5f) < shown(1.0f));
  // It stands still with the machine.
  race.Press(Control::BACK);
  REQUIRE(screen.CurrentPhase() == Phase::PAUSE);
  CHECK(shown(0.0f) == shown(1.0f));
  race.Press(Control::BACK);
  int ticks = 0;
  for (; screen.ZoneOn(course, 0, 1.0f); ++ticks) {
    race.Tick({Control::BUTTON});
  }
  CHECK(ticks < 24);
}

TEST_CASE("a boost pad brings a rush, which waits in a pause") {
  Course course = LongStraight();
  course.zones = {{.segment = 1, .end = 0.5f, .right = 1.0f}};
  Race race(course);
  race.FlyBy();
  const RaceScreen& screen = race.Screen();
  for (int ticks = 0; screen.RushOf(0, 1.0f) == 0.0f; ++ticks) {
    REQUIRE(ticks < 1000);
    race.Tick({Control::BUTTON});
  }
  // None before the pad, however long it is driven.
  CHECK(screen.ZoneOn(course, 0, 1.0f));
  race.Hold({Control::BUTTON}, 5);
  const float rush = screen.RushOf(0, 1.0f);
  CHECK(rush > 0.3f);
  race.Press(Control::BACK);
  REQUIRE(screen.CurrentPhase() == Phase::PAUSE);
  race.Hold({}, 20);
  CHECK(screen.RushOf(0, 0.0f) == screen.RushOf(0, 1.0f));
}

TEST_CASE("a rush fades while the car falls, and the view with it") {
  // A pad right before the road's end, over which the player's car falls.
  Course course = ace::tests::StraightCourse();
  ace::tests::SetKind(course.segments.at(1), RoadKind::GAP);
  course.zones = {{.end = 1.0f, .right = 1.0f}};
  Race race(course);
  const RaceScreen& screen = race.Screen();
  CHECK(screen.IsPlayersCamera());
  race.FlyBy();
  CHECK(screen.IsPlayersCamera());
  race.Through(Phase::RACE, {Control::BUTTON});
  REQUIRE(screen.CurrentPhase() == Phase::FAILURE);
  REQUIRE(screen.FailureOf() == Failure::FELL_OFF);
  float last = screen.RushOf(0, 1.0f);
  CHECK(last > 0.5f);
  bool isBehind = true;
  for (int tick = 0; tick < 60; ++tick) {
    race.Tick();
    // It goes on from the last picture, and never back to an earlier one.
    CHECK(screen.RushOf(0, 0.0f) == last);
    CHECK(screen.RushOf(0, 1.0f) < last);
    last = screen.RushOf(0, 1.0f);
    for (int car = 1; car < ace::game::CARS; ++car) {
      CHECK(screen.RushOf(car, 0.0f) == screen.RushOf(car, 1.0f));
    }
    // The camera looks after it first, and cuts to another place then.
    CHECK((isBehind || !screen.IsPlayersCamera()));
    isBehind = screen.IsPlayersCamera();
  }
  CHECK(last < 0.1f);
}

TEST_CASE("a replay's cameras are not the player's") {
  const Course course = LongStraight();
  Race race(course, {.mode = RaceMode::REPLAY}, 1,
            ace::tests::DrivenOn(course, 1));
  race.FlyBy();
  race.Tick();
  CHECK(!race.Screen().IsPlayersCamera());
}

TEST_CASE("a race starts with the view it is given, and says which is picked") {
  const Course course = LongStraight();
  RaceScreen screen(course, {}, 1, {}, 3);
  CHECK(screen.PickedView() == 3);
  CHECK(!screen.ViewShown());
  ace::game::Controls controls;
  const auto tick = [&](const ControlSet& held) {
    controls.Advance(held);
    screen.Advance(course, controls);
  };
  tick({Control::VIEW_1});
  CHECK(screen.ViewShown() == 0);
  // The one there is counts too: it says so again.
  tick({});
  tick({Control::VIEW_1});
  int ticks = 0;
  for (; screen.ViewShown(); ++ticks) {
    REQUIRE(ticks < 100);
    tick({});
  }
  // A second and a half.
  CHECK(ticks == 45);
  CHECK(screen.PickedView() == 0);
}

TEST_CASE("a replay picks its own views and says nothing of the player's") {
  const Course course = LongStraight();
  Replay replay;
  replay.ticks.resize(200, {.button = true});
  RaceScreen screen(course, {.mode = RaceMode::REPLAY}, 1, replay);
  ace::game::Controls controls;
  for (int i = 0; i < 400; ++i) {
    controls.Advance(i % 50 == 0 ? ControlSet{Control::VIEW_4} : ControlSet{});
    screen.Advance(course, controls);
    REQUIRE(!screen.ViewShown());
  }
}

TEST_CASE("what a zone does to a machine runs out in a failure too") {
  Course course = ace::tests::StraightCourse();
  course.baseTime = 2.0;
  const auto fail = [&course] {
    Race race(course);
    race.FlyBy();
    race.Through(Phase::RACE, {Control::BUTTON});
    REQUIRE(race.Screen().FailureOf() == Failure::TIME_OUT);
    return race;
  };
  // A pad just before where the time is out: the machine hardly moves there.
  const ace::game::RoadPlace place = fail().Screen().PlayersCar().State().place;
  REQUIRE(place.along > 0.02f);
  course.zones = {
      {
          .kind = ace::game::ZoneKind::BOOST,
          .segment = place.segment,
          .begin = place.along - 0.001f,
          .end = place.along - 0.0004f,
          .left = 0.0f,
          .right = 1.0f,
      },
  };
  Race race = fail();
  REQUIRE(race.Screen().ZoneOn(course, 0, 1.0f).has_value());
  race.Hold({}, 24);
  REQUIRE(race.Screen().CurrentPhase() == Phase::FAILURE);
  CHECK(!race.Screen().ZoneOn(course, 0, 1.0f).has_value());
}

TEST_CASE("Back does something only in the race and in its pause") {
  Course course = LongStraight();
  course.baseTime = 1.0;
  Race race(course);
  CHECK(!race.Screen().TakesBack());
  race.FlyBy();
  CHECK(race.Screen().TakesBack());
  race.Press(Control::BACK);
  REQUIRE(race.Screen().CurrentPhase() == Phase::PAUSE);
  CHECK(race.Screen().TakesBack());
  race.Press(Control::BACK);
  race.Through(Phase::RACE);
  REQUIRE(race.Screen().CurrentPhase() == Phase::FAILURE);
  CHECK(!race.Screen().TakesBack());
}
