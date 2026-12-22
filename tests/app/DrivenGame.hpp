#pragma once

#include "game/Game.hpp"
#include "game/MadeCourse.hpp"

#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <utility>
#include <variant>
#include <vector>

namespace ace::tests {

  // A game on made-up straights, played with one device: it says what it
  // holds in each tick. A replay it asks for is one in which the machine is
  // driven the same way for a minute: it stands still, unless told so.
  class DrivenGame {
  public:
    using Device = std::function<game::ControlSet(const game::Game&)>;
    using Action = std::function<void()>;

    explicit DrivenGame(Device device, const game::CourseSet& replays = {},
                        const game::SaveData& save = {})
        : game(1, replays, save), device(std::move(device)) {}

    void Tick(int count = 1) {
      constexpr int MINUTE = 1820;
      for (int i = 0; i < count; ++i) {
        game.Advance(device(game));
        if (game.NeededReplay()) {
          game.GiveReplay(game::Replay{
              .seconds = 60.0,
              .ticks = std::vector<game::CarInput>(MINUTE, replayed),
          });
        }
        if (game.NeededCourse()) {
          game.GiveCourse(StraightCourse());
        }
      }
    }

    // Until a race is in this phase.
    void WaitFor(game::RaceScreen::Phase phase) {
      constexpr int LONGEST = 600;
      for (int i = 0; i < LONGEST; ++i) {
        const auto* const race =
            std::get_if<game::RaceScreen>(&game.CurrentScreen());
        if (race != nullptr && race->CurrentPhase() == phase) {
          return;
        }
        Tick();
      }
      FAIL("the race never came there");
    }

    [[nodiscard]] const game::RaceScreen& Race() const {
      return std::get<game::RaceScreen>(game.CurrentScreen());
    }

    [[nodiscard]] bool IsInMenu() const {
      return std::holds_alternative<game::MenuScreen>(game.CurrentScreen());
    }

    // Through the opening and the menu to the fly-by of a race in this
    // mode, on the first course: goOn presses what goes on, and toNext
    // turns to the next choice.
    void GoToRace(game::MenuScreen::Choice mode, const Action& goOn,
                  const Action& toNext) {
      constexpr int PATIENCE = 400;
      // Into the opening's last part, and then into the menu.
      for (int i = 0; i < PATIENCE && !IsInMenu(); ++i) {
        goOn();
        Tick(5);
      }
      REQUIRE(IsInMenu());
      Tick(60);
      GoOnPage(goOn);
      while (std::get<game::MenuScreen>(game.CurrentScreen()).Chosen() !=
             mode) {
        toNext();
        Tick(15);
      }
      // The mode, then the machine, the stage and the course, as far as
      // the mode asks for them.
      for (int page = 0; page < 4 && std::holds_alternative<game::MenuScreen>(
                                         game.CurrentScreen());
           ++page) {
        GoOnPage(goOn);
      }
      WaitFor(game::RaceScreen::Phase::FLY_BY);
    }

    // Goes on from a page of the menu, and waits for the next.
    void GoOnPage(const Action& goOn) {
      constexpr int PAGE = 45;
      goOn();
      Tick(PAGE);
    }

    game::Game game;
    Device device;
    game::CarInput replayed;
  };

}  // namespace ace::tests
