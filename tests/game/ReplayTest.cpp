// Races that are recorded and played back: every car goes the same way
// again, down to the last bit.
#include "GamePlayer.hpp"
#include "MadeCourse.hpp"
#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "assets/ReplayFolders.hpp"
#include "game/RaceScreen.hpp"
#include "game/Replay.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <filesystem>
#include <functional>
#include <utility>
#include <vector>

using ace::game::Car;
using ace::game::CarInput;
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

  // Drives the game's own courses: every few ticks it tries on a copy of the
  // car what steering to each side, or not, would lead to.
  class Scout {
  public:
    explicit Scout(const Course& course) : course(&course) {}

    ControlSet operator()(const RaceScreen& race, int tick) {
      constexpr int EVERY = 4;
      if (tick % EVERY == 0) {
        Choose(race.PlayersCar());
      }
      ControlSet held{Control::BUTTON};
      if (best.left) {
        held.Add(Control::LEFT);
      }
      if (best.right) {
        held.Add(Control::RIGHT);
      }
      return held;
    }

  private:
    void Choose(const Car& car) {
      float most = -1.0e9f;
      for (const CarInput& input : {
               CarInput{.button = true},
               CarInput{.button = true, .left = true},
               CarInput{.button = true, .right = true},
           }) {
        if (const float worth = Worth(car, input); worth > most) {
          most = worth;
          best = input;
        }
      }
    }

    // How far the car comes this way, less what it costs: power, and being
    // away from the middle.
    [[nodiscard]] float Worth(Car car, const CarInput& input) const {
      constexpr int STEER = 6;
      constexpr int STRAIGHT = 18;
      constexpr float LOST = 1000.0f;
      // Across its lane, from 0 to 1.
      constexpr float MIDDLE = 0.5f;
      const auto segments = static_cast<float>(course->segments.size());
      const auto progress = [&] {
        const CarState& state = car.State();
        return static_cast<float>(state.lap) * segments +
               static_cast<float>(state.place.segment) + state.place.along;
      };
      const float power = car.State().power;
      for (int tick = 0; tick < STEER + STRAIGHT; ++tick) {
        car.Advance(*course, tick < STEER ? input : CarInput{.button = true});
      }
      const CarState& state = car.State();
      const float off = state.place.across - MIDDLE;
      return progress() - (power - state.power) * 0.1f - off * off -
             (state.isOnCourse ? 0.0f : LOST);
    }

    const Course* course;
    CarInput best;
  };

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
  ace::tests::SideLane lane;
  const Run driven = Watch(course, {.mode = RaceMode::PRACTICE},
                           [&](const RaceScreen& race, int tick) {
                             // For 30 ticks at the 100th, with a key
                             // held that the pause doesn't take.
                             if (tick == 100 || tick == 130) {
                               return ControlSet{Control::BACK};
                             }
                             if (race.CurrentPhase() == Phase::PAUSE) {
                               return ControlSet{Control::DOWN};
                             }
                             return lane.Next(race.PlayersCar().State());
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
  ace::tests::SideLane lane;
  const Run driven = Watch(course, {.mode = RaceMode::RACING, .power = 30.0f},
                           [&](const RaceScreen& race, int /*tick*/) {
                             return lane.Next(race.PlayersCar().State());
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

TEST_CASE("races driven on the game's own courses play back the same") {
  // One of each stage: each takes the scout a while.
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  for (int stage = 0; stage < ace::game::STAGES; ++stage) {
    const CourseNumber number{.stage = stage, .course = stage};
    const Course& course = courses.at(static_cast<std::size_t>(number.Index()));
    INFO("course " << number.Index());
    const Run driven = Watch(
        course, {.mode = RaceMode::PRACTICE, .machine = stage}, Scout(course));
    REQUIRE(driven.end == Phase::RESULTS);
    CheckSame(driven,
              Watch(course, Playing(driven.replay), Nothing, driven.replay));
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
