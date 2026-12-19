#pragma once

#include "game/CarState.hpp"
#include "game/Controls.hpp"
#include "game/Course.hpp"
#include "game/Game.hpp"
#include "game/GameRunner.hpp"
#include "game/RaceScreen.hpp"
#include "game/Replay.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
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

  // Keeps a car on a made-up straight (MadeCourse.hpp) to one side of the
  // road, out of the way of the others, which drive down its middle.
  class SideLane {
  public:
    // What to hold in this tick; push: the button too.
    game::ControlSet Next(const game::CarState& car, bool push = true) {
      constexpr float FROM = 0.25f;
      constexpr float TO = 0.35f;
      // How many ticks ahead it looks.
      constexpr float AHEAD = 40.0f;
      const float across = car.place.across;
      const float soon = across + AHEAD * (across - before);
      before = across;
      game::ControlSet held;
      if (push) {
        held.Add(game::Control::BUTTON);
      }
      if (soon < FROM) {
        held.Add(game::Control::RIGHT);
      }
      if (soon > TO) {
        held.Add(game::Control::LEFT);
      }
      return held;
    }

  private:
    float before = 0.5f;
  };

  // A race on a made-up straight, driven in the side lane and recorded.
  inline game::Replay DrivenOn(const game::Course& course, int machine = 0) {
    constexpr int LONGEST = 5000;
    game::RaceScreen race(
        course, {.mode = game::RaceMode::PRACTICE, .machine = machine}, 1);
    game::Controls controls;
    SideLane lane;
    while (race.CurrentPhase() != game::RaceScreen::Phase::RESULTS &&
           race.Ticks() < LONGEST) {
      controls.Advance(race.IsFlyingBy()
                           ? game::ControlSet{}
                           : lane.Next(race.PlayersCar().State()));
      static_cast<void>(race.Advance(course, controls));
    }
    return race.RaceReplay();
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
                     std::chrono::nanoseconds frame, std::uint64_t seed = 1) {
    constexpr int OTHER_MACHINE = 2;
    game::Game game(seed, game::CourseSet{}.set());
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
