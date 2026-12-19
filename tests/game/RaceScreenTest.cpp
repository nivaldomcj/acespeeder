#include "GamePlayer.hpp"
#include "MadeCourse.hpp"
#include "game/Grid.hpp"
#include "game/RaceScreen.hpp"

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
using Catch::Matchers::WithinAbs;
using Event = ace::game::RaceScreen::Event;
using Phase = ace::game::RaceScreen::Phase;
using Failure = ace::game::RaceScreen::Failure;
using EndingStep = ace::game::RaceScreen::EndingStep;
using ResultStep = ace::game::RaceScreen::ResultStep;
using Word = ace::game::RaceScreen::Word;

namespace {

  // A race on a course, and what it told the game.
  class Race {
  public:
    explicit Race(const Course& course, const RaceSetup& setup = {},
                  std::uint64_t looks = 1, Replay played = {})
        : course(course), screen(course, setup, looks, std::move(played)) {}

    // Holds these controls for so many ticks, or until the screen is over.
    void Hold(const ControlSet& held, int most = 1) {
      for (int i = 0; i < most && !IsOver(); ++i) {
        Tick(held);
      }
    }

    void Tick(const ControlSet& held = {}) {
      controls.Advance(held);
      last = screen.Advance(course, controls);
      if (last == Event::REPLAY_SAVED) {
        saved = true;
      } else if (last == Event::RESULTS_TAKEN) {
        taken = true;
      } else if (last) {
        end = last;
      }
    }

    // One tick down, one tick up.
    void Press(Control control) {
      Tick({control});
      Tick();
    }

    // Holds these until the fly-by is over.
    void FlyBy(const ControlSet& held = {}) {
      while (screen.IsFlyingBy()) {
        REQUIRE(screen.Ticks() < 1000);
        Tick(held);
      }
    }

    // Ticks, holding these, until the phase changes; returns how many.
    int Through(Phase phase, const ControlSet& held = {}) {
      int ticks = 0;
      while (screen.CurrentPhase() == phase && !IsOver()) {
        REQUIRE(ticks < 10'000);
        Tick(held);
        ++ticks;
      }
      return ticks;
    }

    // The same, until the step of a failure or a game over changes.
    int Through(EndingStep step, const ControlSet& held = {}) {
      int ticks = 0;
      const Phase phase = screen.CurrentPhase();
      while (screen.CurrentPhase() == phase &&
             screen.CurrentEndingStep() == step && !IsOver()) {
        REQUIRE(ticks < 10'000);
        Tick(held);
        ++ticks;
      }
      return ticks;
    }

    // The same, until the step of the results changes.
    int Through(ResultStep step, const ControlSet& held = {}) {
      int ticks = 0;
      while (screen.CurrentPhase() == Phase::RESULTS &&
             screen.CurrentResultStep() == step && !IsOver()) {
        REQUIRE(ticks < 10'000);
        Tick(held);
        ++ticks;
      }
      return ticks;
    }

    // On a made-up straight to the finish, out of the others' way; a
    // replay is only watched.
    void DriveToTheEnd(bool isReplay = false) {
      FlyBy();
      ace::tests::SideLane lane;
      for (int tick = 0; screen.CurrentPhase() == Phase::RACE; ++tick) {
        REQUIRE(tick < 5000);
        Tick(isReplay ? ControlSet{} : lane.Next(screen.PlayersCar().State()));
      }
    }

    [[nodiscard]] bool IsOver() const {
      return end.has_value();
    }

    [[nodiscard]] std::optional<Event> End() const {
      return end;
    }

    [[nodiscard]] bool HasTaken() const {
      return taken;
    }

    [[nodiscard]] bool HasSaved() const {
      return saved;
    }

    [[nodiscard]] const RaceScreen& Screen() const {
      return screen;
    }

    [[nodiscard]] const Course& TheCourse() const {
      return course;
    }

  private:
    Course course;
    RaceScreen screen;
    Controls controls;
    std::optional<Event> last;
    std::optional<Event> end;
    bool taken = false;
    bool saved = false;
  };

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

TEST_CASE("the time-out screen lasts as long as the original's") {
  Course course = LongStraight();
  course.baseTime = 1.0;
  Race race(course);
  race.FlyBy();
  race.Through(Phase::RACE);
  CHECK(std::abs(race.Through(Phase::FAILURE) - 334) <= 2);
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
  CHECK(WordOn(race.Screen()) == Word::COURSE_OUT);

  race.Through(Phase::FAILURE);
  CHECK(race.End() == Event::FAILED);
  CHECK(race.Screen().PlayersCar().State().pose.position.y == 0.0f);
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
