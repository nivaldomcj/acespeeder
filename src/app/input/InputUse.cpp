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
      constexpr std::array VIEWS{
          game::Control::VIEW_1,
          game::Control::VIEW_2,
          game::Control::VIEW_3,
          game::Control::VIEW_4,
      };
      return VIEWS.at(static_cast<std::size_t>(race.PickedView() + 1) %
                      VIEWS.size());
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
    return {
        .isRace = race != nullptr,
        .isWatching = race != nullptr && IsRacing(*race) &&
                      game.Setup().mode == game::RaceMode::REPLAY &&
                      !game.Setup().isAttract,
    };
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
