// Races that are recorded and played back: every car goes the same way
// again, down to the last bit.
#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "assets/player/ReplayFile.hpp"
#include "assets/player/ReplayFolders.hpp"
#include "game/GamePlayer.hpp"
#include "game/MadeCourse.hpp"
#include "game/Scout.hpp"
#include "game/race/Replay.hpp"
#include "game/screens/RaceScreen.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

using ace::game::CarState;
using ace::game::Control;
using ace::game::Controls;
using ace::game::ControlSet;
using ace::game::Course;
using ace::game::CourseNumber;
using ace::game::RaceMode;
using ace::game::RaceScreen;
using ace::game::RaceSetup;
using ace::game::Replay;
using ace::tests::Scout;
using Phase = ace::game::RaceScreen::Phase;

namespace {

  // What a race did: all eight cars after each of its ticks.
  struct Run {
    std::vector<std::vector<CarState>> ticks;
    Replay replay;
    double time = 0.0;
    double bestLap = 0.0;
    int place = 0;
    int bumps = 0;
    int raceTicks = 0;
    Phase end = Phase::RACE;
  };

  // What to hold in each tick of the race, from the screen and how many
  // ticks of it went by, the paused ones too.
  using Driver = std::function<ControlSet(const RaceScreen&, int)>;

  Run Watch(const Course& course, const RaceSetup& setup, const Driver& driver,
            Replay played = {}) {
    constexpr int LONGEST = 20'000;
    RaceScreen race(course, setup, 1, std::move(played));
    Controls controls;
    while (race.IsFlyingBy()) {
      controls.Advance({});
      static_cast<void>(race.Advance(course, controls));
    }
    Run run;
    for (int tick = 0; tick < LONGEST && (race.CurrentPhase() == Phase::RACE ||
                                          race.CurrentPhase() == Phase::PAUSE);
         ++tick) {
      controls.Advance(driver(race, tick));
      static_cast<void>(race.Advance(course, controls));
      run.bumps += static_cast<int>(race.Bumps().size());
      if (race.RaceTicks() > run.raceTicks) {
        std::vector<CarState>& cars = run.ticks.emplace_back();
        for (const auto& car : race.Cars()) {
          cars.push_back(car.State());
        }
        run.raceTicks = race.RaceTicks();
      }
    }
    run.replay = race.RaceReplay();
    run.time = race.Clock().Time();
    run.bestLap = race.BestLap();
    run.place = race.FinishingPlace();
    run.end = race.CurrentPhase();
    return run;
  }

  ControlSet Nothing(const RaceScreen& /*race*/, int /*tick*/) {
    return {};
  }

  RaceSetup Playing(const Replay& replay) {
    return {.mode = RaceMode::REPLAY, .machine = replay.machine};
  }

  // The power is left out: a replay always starts with all of it.
  bool WentTheSameWay(const Run& one, const Run& other) {
    if (one.ticks.size() != other.ticks.size()) {
      return false;
    }
    for (std::size_t tick = 0; tick < one.ticks.size(); ++tick) {
      for (std::size_t car = 0; car < one.ticks.at(tick).size(); ++car) {
        CarState first = one.ticks.at(tick).at(car);
        first.power = other.ticks.at(tick).at(car).power;
        if (first != other.ticks.at(tick).at(car)) {
          return false;
        }
      }
    }
    return true;
  }

  // Both played back and as it was driven.
  void CheckSame(const Run& driven, const Run& watched) {
    CHECK(watched.end == Phase::RESULTS);
    CHECK(WentTheSameWay(driven, watched));
    CHECK(watched.time == driven.time);
    CHECK(watched.bestLap == driven.bestLap);
    CHECK(watched.place == driven.place);
    CHECK(watched.bumps == driven.bumps);
  }

  // A straight of three laps.
  Course Laps() {
    Course course = ace::tests::StraightCourse();
    course.laps = 3;
    return course;
  }

  // Straight on, down the middle, where the others are and slower.
  ControlSet AmongTheOthers(const RaceScreen& /*race*/, int /*tick*/) {
    return {Control::BUTTON};
  }

}  // namespace

TEST_CASE("a recorded race plays back the same, bumps and all") {
  const Course course = ace::tests::StraightCourse();
  const Run driven =
      Watch(course, {.mode = RaceMode::RACING, .machine = 4}, AmongTheOthers);
  REQUIRE(driven.end == Phase::RESULTS);
  CHECK(driven.bumps > 0);
  CHECK(driven.replay.machine == 4);
  CHECK(driven.replay.ticks.size() == driven.ticks.size());
  CheckSame(driven,
            Watch(course, Playing(driven.replay), Nothing, driven.replay));
}

TEST_CASE("pauses leave no trace in a replay, recorded or played") {
  const Course course = Laps();
  const Run driven =
      Watch(course, {.mode = RaceMode::PRACTICE},
            [&](const RaceScreen& race, int tick) {
              // For 30 ticks at the 100th, with a key
              // held that the pause doesn't take.
              if (tick == 100 || tick == 130) {
                return ControlSet{Control::BACK};
              }
              if (race.CurrentPhase() == Phase::PAUSE) {
                return ControlSet{Control::DOWN};
              }
              return ace::tests::KeepToSide(race.PlayersCar().State());
            });
  REQUIRE(driven.end == Phase::RESULTS);
  const Run watched = Watch(
      course, Playing(driven.replay),
      [](const RaceScreen& /*race*/, int tick) {
        return tick == 40 || tick == 90 ? ControlSet{Control::BUTTON}
                                        : ControlSet{};
      },
      driven.replay);
  CheckSame(driven, watched);
}

TEST_CASE("the keys held while a replay plays change nothing") {
  const Course course = Laps();
  const Replay replay = ace::tests::DrivenOn(course, 2);
  const Run left = Watch(course, Playing(replay), Nothing, replay);
  const Run held = Watch(
      course, Playing(replay),
      [](const RaceScreen& /*race*/, int tick) {
        return tick % 3 == 0 ? ControlSet{Control::LEFT}
                             : ControlSet{Control::RIGHT, Control::DOWN};
      },
      replay);
  CheckSame(left, held);
  // Nothing is recorded over it.
  CHECK(held.replay == replay);
}

TEST_CASE("a race begun with little power plays back the same with all") {
  // Racing hands the power left on to the next course; the file doesn't say
  // how much there was.
  const Course course = Laps();
  const Run driven =
      Watch(course, {.mode = RaceMode::RACING, .power = 30.0f},
            [&](const RaceScreen& race, int /*tick*/) {
              return ace::tests::KeepToSide(race.PlayersCar().State());
            });
  REQUIRE(driven.end == Phase::RESULTS);
  CHECK(driven.ticks.back().front().power <= 30.0f);
  const Run watched =
      Watch(course, Playing(driven.replay), Nothing, driven.replay);
  CheckSame(driven, watched);
  CHECK(watched.ticks.back().front().power > 60.0f);
}

TEST_CASE("a replay that breaks off ends one tick after its last key") {
  const Course course = Laps();
  Replay replay = ace::tests::DrivenOn(course);
  SECTION("in the middle") {
    replay.ticks.resize(200);
  }
  SECTION("at the start") {
    replay.ticks.clear();
  }
  const Run watched = Watch(course, Playing(replay), Nothing, replay);
  CHECK(watched.end == Phase::RESULTS);
  CHECK(watched.ticks.size() == replay.ticks.size() + 1);
}

TEST_CASE("a replay steers as its own race did, and only the player") {
  const Course course = Laps();
  Replay replay{.machine = 3};
  // Round and round in the first straight.
  replay.ticks.assign(60, {.left = true});
  const auto turned = [&](int percent) {
    replay.steeringPercent = percent;
    const Run watched = Watch(course, Playing(replay), Nothing, replay);
    REQUIRE(watched.ticks.size() > 40);
    for (const CarState& other : watched.ticks.at(40) | std::views::drop(1)) {
      CHECK(other.steeringPercent == ace::game::ORIGINAL_STEERING);
    }
    return watched.ticks.at(40).front();
  };
  const CarState original = turned(ace::game::ORIGINAL_STEERING);
  const CarState less = turned(75);
  const CarState more = turned(125);
  CHECK(original.steeringPercent == ace::game::ORIGINAL_STEERING);
  CHECK(less.steeringPercent == 75);
  CHECK(more.steeringPercent == 125);
  CHECK(less.pose.orientation != original.pose.orientation);
  CHECK(more.pose.orientation != original.pose.orientation);
}

TEST_CASE("a race with the brake plays back the same, also from its file") {
  const Course course = Laps();
  // Off and on, now with the button and now without it.
  const Run driven = Watch(
      course, {.mode = RaceMode::PRACTICE, .machine = 3},
      [](const RaceScreen& race, int tick) {
        ControlSet held = ace::tests::KeepToSide(race.PlayersCar().State());
        if (tick % 100 >= 80) {
          held.Add(Control::BRAKE);
          held.Set(Control::BUTTON, tick % 200 >= 100);
        }
        return held;
      });
  REQUIRE(driven.end == Phase::RESULTS);
  const Run faster =
      Watch(course, {.mode = RaceMode::PRACTICE, .machine = 3},
            [](const RaceScreen& race, int /*tick*/) {
              return ace::tests::KeepToSide(race.PlayersCar().State());
            });
  CHECK(driven.time > faster.time);
  const Replay kept = ace::assets::ReadReplay(
      ace::assets::WriteReplay(driven.replay), "made.dat");
  CHECK(kept.ticks == driven.replay.ticks);
  CheckSame(driven, Watch(course, Playing(kept), Nothing, kept));
}

TEST_CASE("races driven on the game's own courses play back the same") {
  // One of each stage: each takes the scout a while. The machines steer as
  // little and as much as any does, or as the original's.
  constexpr std::array STEERINGS{75, 125, 100};
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  for (int stage = 0; stage < ace::game::STAGES; ++stage) {
    const CourseNumber number{.stage = stage, .course = stage};
    const Course& course = courses.at(static_cast<std::size_t>(number.Index()));
    INFO("course " << number.Index());
    const int steering =
        STEERINGS.at(static_cast<std::size_t>(stage) % STEERINGS.size());
    // Every other one with a strength of its own.
    std::optional<ace::game::MachineStrength> strength;
    if (stage % 2 == 1) {
      strength = {.topThrust = 2.95f, .boost = 9.0f, .jump = 4.5f};
    }
    const Run driven = Watch(course,
                             {
                                 .mode = RaceMode::PRACTICE,
                                 .machine = stage,
                                 .steeringPercent = steering,
                                 .strength = strength,
                             },
                             Scout(course));
    REQUIRE(driven.end == Phase::RESULTS);
    CHECK(driven.replay.steeringPercent == steering);
    CHECK(driven.replay.strength == strength);
    // By way of its file.
    const Replay kept = ace::assets::ReadReplay(
        ace::assets::WriteReplay(driven.replay), "made.dat");
    CheckSame(driven, Watch(course, Playing(kept), Nothing, kept));
  }
}

// For analysis/phase2/tracer/car.py, which runs them in the original's own
// code; OpponentReferenceTest.cpp then compares the two.
TEST_CASE("write a replay of our own on every course", "[.replays]") {
  const std::filesystem::path folder =
      ace::tests::LocalPath("analysis/phase2/car") / "port";
  std::filesystem::create_directories(folder);
  const ace::assets::ReplayFolders replays({}, folder);
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  for (int i = 0; i < ace::game::COURSES; ++i) {
    const Course& course = courses.at(static_cast<std::size_t>(i));
    const Run driven =
        Watch(course,
              {.mode = RaceMode::PRACTICE, .machine = i % ace::game::MACHINES},
              Scout(course));
    INFO("course " << i);
    REQUIRE(driven.end == Phase::RESULTS);
    replays.Store(CourseNumber::At(i), driven.replay);
  }
}
