#pragma once

#include "game/Controls.hpp"
#include "game/Course.hpp"
#include "game/Game.hpp"
#include "game/GameRunner.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <set>
#include <variant>
#include <vector>

namespace ace::tests {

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
  };

  // Plays a script from the start, with frames of this length and a picture
  // after each, through the same runner as the app.
  inline Played Play(const Script& script, const Courses& courses,
                     std::chrono::nanoseconds frame, std::uint64_t seed = 1) {
    game::Game game(seed, game::CourseSet{}.set());
    game::GameRunner runner;
    game::Fingerprint all;
    Played played;
    const std::vector<game::ControlSet>& ticks = script.Ticks();
    std::size_t next = 0;
    const auto takeControls = [&] {
      // A frame can owe more ticks than the script has left.
      if (next == ticks.size()) {
        return game::ControlSet{};
      }
      all.Add(game.StateFingerprint());
      played.screens.insert(game.CurrentScreen().index());
      return ticks.at(next++);
    };
    while (next < ticks.size()) {
      runner.Advance(game, frame, takeControls, courses);
      if (const auto* race =
              std::get_if<game::RaceScreen>(&game.CurrentScreen())) {
        // What a picture reads must not change the game.
        static_cast<void>(race->Ride().Camera().At(runner.Fraction()));
      }
    }
    played.fingerprint = all.Value();
    return played;
  }

}  // namespace ace::tests
