#pragma once

#include "game/Game.hpp"
#include "game/GameRunner.hpp"
#include "game/base/Controls.hpp"
#include "game/car/CarState.hpp"
#include "game/course/Course.hpp"
#include "game/course/RaceSetup.hpp"
#include "game/player/SaveData.hpp"
#include "game/race/Replay.hpp"
#include "game/screens/MenuScreen.hpp"
#include "game/screens/RaceScreen.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <variant>
#include <vector>

namespace ace::tests {

  // What to hold in this tick of a race to get around WideRing.
  inline game::ControlSet AroundTheRing(int tick) {
    game::ControlSet held{game::Control::BUTTON};
    if (tick % 2 == 1) {
      held.Add(game::Control::RIGHT);
    }
    return held;
  }

  // What to hold in this tick to keep a car on a made-up straight
  // (MadeCourse.hpp) to one side of the road, out of the way of the others,
  // which drive down its middle. push: the button too.
  inline game::ControlSet KeepToSide(const game::CarState& car,
                                     bool push = true) {
    constexpr float LANE = 0.3f;
    // How far its nose turns towards the lane, for how far off it is, and at
    // most; the straight runs along z.
    constexpr float TURN = 0.5f;
    constexpr float MOST = 0.1f;
    constexpr float NEAR_ENOUGH = 0.01f;
    // It goes on turning for a while once a key is let go: by so much, for
    // the square of its steering.
    constexpr float GOES_ON = 90.0f;
    const float wanted =
        std::clamp((LANE - car.place.across) * TURN, -MOST, MOST);
    const float still = GOES_ON * car.steering * std::abs(car.steering) *
                        static_cast<float>(car.steeringPercent) /
                        static_cast<float>(game::ORIGINAL_STEERING);
    const float off = wanted - (car.pose.orientation.forward.x + still);
    game::ControlSet held;
    if (push) {
      held.Add(game::Control::BUTTON);
    }
    if (off > NEAR_ENOUGH) {
      held.Add(game::Control::RIGHT);
    }
    if (off < -NEAR_ENOUGH) {
      held.Add(game::Control::LEFT);
    }
    return held;
  }

  // A race on a made-up straight, driven in the side lane and recorded.
  inline game::Replay DrivenOn(const game::Course& course, int machine = 0) {
    constexpr int LONGEST = 5000;
    game::RaceScreen race(
        course, {.mode = game::RaceMode::PRACTICE, .machine = machine}, 1);
    game::Controls controls;
    while (race.CurrentPhase() != game::RaceScreen::Phase::RESULTS &&
           race.Ticks() < LONGEST) {
      controls.Advance(race.IsFlyingBy()
                           ? game::ControlSet{}
                           : KeepToSide(race.PlayersCar().State()));
      static_cast<void>(race.Advance(course, controls));
    }
    return race.RaceReplay();
  }

  // How many ticks go by until a screen says it is over, with the button
  // pressed in one of them (none: -1). 0 when it never does.
  inline int TicksUntilOver(
      const std::function<bool(const game::Controls&)>& advance,
      int pressAt = -1) {
    constexpr int LONGEST = 10'000;
    game::Controls controls;
    for (int tick = 0; tick < LONGEST; ++tick) {
      controls.Advance(tick == pressAt ? game::ControlSet{game::Control::BUTTON}
                                       : game::ControlSet{});
      if (advance(controls)) {
        return tick + 1;
      }
    }
    return 0;
  }

  // The controls held in each tick of a game that is played without a
  // player.
  class Script {
  public:
    Script& Wait(int count) {
      return Hold({}, count);
    }

    Script& Hold(const game::ControlSet& controls, int count) {
      ticks.insert(ticks.end(), static_cast<std::size_t>(count), controls);
      return *this;
    }

    Script& Append(const Script& other) {
      ticks.insert(ticks.end(), other.ticks.begin(), other.ticks.end());
      return *this;
    }

    // Goes around WideRing for so many ticks.
    Script& DriveAround(int count) {
      for (int tick = 0; tick < count; ++tick) {
        Hold(AroundTheRing(tick), 1);
      }
      return *this;
    }

    // One tick down, one tick up.
    Script& Press(game::Control control) {
      return Hold({control}, 1).Wait(1);
    }

    [[nodiscard]] const std::vector<game::ControlSet>& Ticks() const {
      return ticks;
    }

  private:
    std::vector<game::ControlSet> ticks;
  };

  // What a player picks in the menu.
  struct Pick {
    game::MenuScreen::Choice mode = game::MenuScreen::Choice::RACING;
    int machine = 0;
    game::CourseNumber course;
  };

  // From the tick in which the menu opens through its pages to a race, or as
  // far as the menu lets one. The doors close after it, for 61 ticks. last:
  // the race the player picked before, on which the menu opens; save: the
  // game's, which decides where some pages start then; stages: how many
  // there are.
  inline Script ThroughMenu(const Pick& pick, const game::RaceSetup& last = {},
                            const game::SaveData& save = {},
                            int stages = game::STAGES) {
    using Choice = game::MenuScreen::Choice;
    // Until the title takes the button, and from one page to the next.
    constexpr int TITLE = 55;
    constexpr int PAGE = 43;
    constexpr int TURN = 11;
    Script script;
    // Turns right from one choice to another, of so many, and takes it.
    const auto choose = [&script](int from, int to, int count) {
      for (int step = 0; step < (to - from + count) % count; ++step) {
        script.Press(game::Control::RIGHT).Wait(TURN);
      }
      script.Press(game::Control::BUTTON);
    };
    script.Wait(TITLE).Press(game::Control::BUTTON).Wait(PAGE);
    choose(static_cast<int>(game::MenuScreen::ChoiceOf(last.mode)),
           static_cast<int>(pick.mode), game::MenuScreen::CHOICES);
    if (pick.mode == Choice::SETTINGS || pick.mode == Choice::EXIT) {
      return script.Wait(PAGE);
    }
    const game::RaceSetup start =
        game::MenuScreen::PagesStart(pick.mode, last, save);
    if (pick.mode != Choice::REPLAY) {
      script.Wait(PAGE);
      choose(start.machine, pick.machine, game::MACHINES);
    }
    script.Wait(PAGE);
    choose(start.course.stage, pick.course.stage, stages);
    if (pick.mode != Choice::RACING) {
      script.Wait(PAGE);
      const int courses = game::CoursesIn(pick.course.stage);
      choose(start.course.course < courses ? start.course.course : 0,
             pick.course.course, courses);
    }
    return script;
  }

  // A save with which every stage can be raced.
  inline game::SaveData AllOpen() {
    game::SaveData save;
    save.bestRanks.fill(game::Rank::F);
    return save;
  }

  // The courses a test plays on, by their number.
  using Courses = game::GameRunner::LoadCourse;

  struct Played {
    // Of the state before every tick.
    std::uint64_t fingerprint = 0;
    // The kinds of screen it came to, by their place in game::Screen.
    std::set<std::size_t> screens;
    // What the track's zones did to the player's car.
    std::set<game::ZoneKind> zones;
    // How many times that car fell off, and was bumped by another one.
    int falls = 0;
    int bumps = 0;
    // What the races went through, and how many were finished.
    std::set<game::RaceScreen::Phase> phases;
    int finishes = 0;
  };

  // Plays a script from the start, with frames of this length and a picture
  // after each, through the same runner as the app.
  inline Played Play(const Script& script, const Courses& courses,
                     std::chrono::nanoseconds frame, std::uint64_t seed = 1,
                     const game::SaveData& save = {},
                     int stages = game::STAGES) {
    constexpr int OTHER_MACHINE = 2;
    game::Game game(seed, game::CourseSet{}.set(), save, {}, stages);
    game::GameRunner runner;
    game::Fingerprint all;
    Played played;
    const std::vector<game::ControlSet>& ticks = script.Ticks();
    std::size_t next = 0;
    bool wasOnCourse = true;
    auto lastPhase = game::RaceScreen::Phase::FLY_BY;
    const auto takeControls = [&] {
      // A frame can owe more ticks than the script has left.
      if (next == ticks.size()) {
        return game::ControlSet{};
      }
      all.Add(game.StateFingerprint());
      played.screens.insert(game.CurrentScreen().index());
      if (const auto* race =
              std::get_if<game::RaceScreen>(&game.CurrentScreen())) {
        const game::CarState& car = race->PlayersCar().State();
        if (car.zone.isActive) {
          played.zones.insert(car.zone.kind);
        }
        played.falls += wasOnCourse && !car.isOnCourse ? 1 : 0;
        played.bumps += static_cast<int>(race->Bumps().size());
        wasOnCourse = car.isOnCourse;
        const game::RaceScreen::Phase phase = race->CurrentPhase();
        played.finishes +=
            phase == game::RaceScreen::Phase::RESULTS && phase != lastPhase ? 1
                                                                            : 0;
        played.phases.insert(phase);
        lastPhase = phase;
      }
      return ticks.at(next++);
    };
    while (next < ticks.size()) {
      runner.Advance(game, frame, takeControls, courses,
                     [&](const game::CourseNumber& number) {
                       // The last race that was kept, or on any course but
                       // its own the same keys in another machine.
                       game::Replay replay = game.KeptReplay();
                       if (number != game.KeptReplayCourse()) {
                         replay.machine = OTHER_MACHINE;
                         // As strong as the original's.
                         replay.strength.reset();
                       }
                       return std::optional(replay);
                     });
      if (const auto* race =
              std::get_if<game::RaceScreen>(&game.CurrentScreen())) {
        // What a picture reads must not change the game.
        static_cast<void>(race->Camera().At(runner.Fraction()));
        static_cast<void>(race->PictureOfCar(runner.Fraction()));
      }
    }
    played.fingerprint = all.Value();
    return played;
  }

}  // namespace ace::tests
