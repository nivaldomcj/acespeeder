#pragma once

#include "game/GamePlayer.hpp"
#include "game/base/Controls.hpp"
#include "game/course/Course.hpp"
#include "game/course/RaceSetup.hpp"
#include "game/race/Replay.hpp"
#include "game/screens/RaceScreen.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <optional>
#include <utility>

namespace ace::tests {

  // A race on a course, and what it told the game.
  class Race {
    using Event = game::RaceScreen::Event;
    using Phase = game::RaceScreen::Phase;
    using EndingStep = game::RaceScreen::EndingStep;
    using ResultStep = game::RaceScreen::ResultStep;

  public:
    explicit Race(const game::Course& course, const game::RaceSetup& setup = {},
                  std::uint64_t looks = 1, game::Replay played = {})
        : course(course), screen(course, setup, looks, std::move(played)) {}

    // Holds these controls for so many ticks, or until the screen is over.
    void Hold(const game::ControlSet& held, int most = 1) {
      for (int i = 0; i < most && !IsOver(); ++i) {
        Tick(held);
      }
    }

    void Tick(const game::ControlSet& held = {}) {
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
    void Press(game::Control control) {
      Tick({control});
      Tick();
    }

    // Holds these until the fly-by is over.
    void FlyBy(const game::ControlSet& held = {}) {
      while (screen.IsFlyingBy()) {
        REQUIRE(screen.Ticks() < 1000);
        Tick(held);
      }
    }

    // Ticks, holding these, until the phase changes; returns how many.
    int Through(Phase phase, const game::ControlSet& held = {}) {
      int ticks = 0;
      while (screen.CurrentPhase() == phase && !IsOver()) {
        REQUIRE(ticks < 10'000);
        Tick(held);
        ++ticks;
      }
      return ticks;
    }

    // The same, until the step of a failure or a game over changes.
    int Through(EndingStep step, const game::ControlSet& held = {}) {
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
    int Through(ResultStep step, const game::ControlSet& held = {}) {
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
        Tick(isReplay ? game::ControlSet{}
                      : lane.Next(screen.PlayersCar().State()));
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

    [[nodiscard]] const game::RaceScreen& Screen() const {
      return screen;
    }

    [[nodiscard]] const game::Course& TheCourse() const {
      return course;
    }

  private:
    game::Course course;
    game::RaceScreen screen;
    game::Controls controls;
    std::optional<Event> last;
    std::optional<Event> end;
    bool taken = false;
    bool saved = false;
  };

}  // namespace ace::tests
