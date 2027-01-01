#include "app/input/InputUse.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <variant>

namespace ace::app {

  namespace {

    using game::MenuScreen;
    using game::RaceScreen;

    // The race the player drives in, or nullptr.
    const RaceScreen* OwnRace(const game::Game& game) {
      return game.Setup().mode == game::RaceMode::REPLAY
                 ? nullptr
                 : std::get_if<RaceScreen>(&game.CurrentScreen());
    }

    bool IsRacing(const RaceScreen& race) {
      return race.CurrentPhase() == RaceScreen::Phase::RACE;
    }

    // The control that picks the view after the one picked now.
    game::Control NextView(const RaceScreen& race) {
      return game::VIEW_CONTROLS.at(
          static_cast<std::size_t>(race.PickedView() + 1) %
          game::VIEW_CONTROLS.size());
    }

    // The side of the answer chosen in the menu's question.
    std::optional<game::Control> AnswerOf(const MenuScreen& menu) {
      if (!menu.IsAskingToDelete()) {
        return std::nullopt;
      }
      return menu.CurrentDeletion() == MenuScreen::Deletion::ASKED_YES
                 ? game::Control::LEFT
                 : game::Control::RIGHT;
    }

  }  // namespace

  platform::Keyboard::Use KeyboardUseOf(const game::Game& game) {
    const auto* const race = std::get_if<RaceScreen>(&game.CurrentScreen());
    platform::Keyboard::Use use{
        .isRace = race != nullptr,
        .isWatching = race != nullptr && IsRacing(*race) &&
                      game.Setup().mode == game::RaceMode::REPLAY &&
                      !game.Setup().isAttract,
    };
    if (const RaceScreen* const own = OwnRace(game);
        own != nullptr && (IsRacing(*own) || own->IsFlyingBy())) {
      use.nextView = NextView(*own);
    }
    return use;
  }

  platform::Touches::Use TouchUseOf(const game::Game& game) {
    if (const auto* const menu =
            std::get_if<MenuScreen>(&game.CurrentScreen())) {
      const MenuScreen::Page page = menu->CurrentPage();
      return {
          .goesBack = page == MenuScreen::Page::MODES ||
                      page == MenuScreen::Page::MACHINES ||
                      page == MenuScreen::Page::STAGES ||
                      page == MenuScreen::Page::COURSES ||
                      page == MenuScreen::Page::SETTINGS,
          .answer = AnswerOf(*menu),
      };
    }
    const RaceScreen* const race = OwnRace(game);
    if (race == nullptr) {
      return {};
    }
    return {
        .isDriving = IsRacing(*race) || race->IsFlyingBy(),
        .canPause = IsRacing(*race),
        .nextView = NextView(*race),
    };
  }

  platform::Gamepads::Use GamepadUseOf(const game::Game& game) {
    platform::Gamepads::Use use;
    if (const auto* const any =
            std::get_if<RaceScreen>(&game.CurrentScreen())) {
      use.canPause = any->TakesBack();
    }
    if (const RaceScreen* const race = OwnRace(game)) {
      use.isRacing = IsRacing(*race);
      if (use.isRacing || race->IsFlyingBy()) {
        use.nextView = NextView(*race);
      }
    }
    return use;
  }

  bool HasWayBack(const game::Game& game) {
    if (const auto* const menu =
            std::get_if<MenuScreen>(&game.CurrentScreen())) {
      return menu->CurrentPage() != MenuScreen::Page::INTRO &&
             menu->CurrentPage() != MenuScreen::Page::TITLE;
    }
    return std::holds_alternative<RaceScreen>(game.CurrentScreen());
  }

  bool WaitsForFocus(const game::Game& game) {
    return !std::holds_alternative<RaceScreen>(game.CurrentScreen()) &&
           !game.IsLeaving();
  }

  std::optional<game::Motors> Feel(const game::Game& game,
                                   game::Vibration& vibration) {
    const RaceScreen* const race = OwnRace(game);
    // The machine explodes when the race has already failed.
    if (game.Saved().options.vibration && race != nullptr &&
        (IsRacing(*race) ||
         race->CurrentPhase() == RaceScreen::Phase::FAILURE)) {
      // The race's own: the game's are empty when the effects are off.
      vibration.Follow(race->Sounds());
      return vibration.Now();
    }
    vibration.Stop();
    return std::nullopt;
  }

}  // namespace ace::app
