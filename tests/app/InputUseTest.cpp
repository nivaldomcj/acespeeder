#include "app/DrivenGame.hpp"
#include "app/InputUse.hpp"

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <utility>
#include <variant>

using ace::app::GamepadUseOf;
using ace::app::HasWayBack;
using ace::app::TouchUseOf;
using ace::game::Control;
using ace::game::ControlSet;
using ace::game::Game;
using ace::game::MenuScreen;
using ace::game::RaceMode;
using ace::game::RaceScreen;
using ace::platform::Gamepads;
using ace::platform::Touches;

namespace {

  // A gamepad that SDL makes up: it comes and goes as a real one does.
  class MadeGamepad {
  public:
    MadeGamepad() {
      SDL_VirtualJoystickDesc about;
      SDL_INIT_INTERFACE(&about);
      about.type = SDL_JOYSTICK_TYPE_GAMEPAD;
      about.naxes = SDL_GAMEPAD_AXIS_COUNT;
      about.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
      id = SDL_AttachVirtualJoystick(&about);
      joystick = SDL_OpenJoystick(id);
      REQUIRE(joystick != nullptr);
    }
    ~MadeGamepad() {
      SDL_CloseJoystick(joystick);
      SDL_DetachVirtualJoystick(id);
    }
    MadeGamepad(const MadeGamepad&) = delete;
    MadeGamepad& operator=(const MadeGamepad&) = delete;
    MadeGamepad(MadeGamepad&&) = delete;
    MadeGamepad& operator=(MadeGamepad&&) = delete;

    [[nodiscard]] SDL_JoystickID Id() const {
      return id;
    }

    void Set(SDL_GamepadButton button, bool isDown) const {
      SDL_SetJoystickVirtualButton(joystick, button, isDown);
    }

  private:
    SDL_JoystickID id = 0;
    SDL_Joystick* joystick = nullptr;
  };

  // A game that only made gamepads play.
  class PaddedGame : public ace::tests::DrivenGame {
  public:
    PaddedGame()
        : DrivenGame([this](const Game& game) {
            SDL_UpdateJoysticks();
            SDL_Event event{};
            // Whatever else this computer has plugged in stays out of it.
            while (SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_FIRST,
                                  SDL_EVENT_LAST) == 1) {
              if (event.gdevice.which == made) {
                gamepads.HandleEvent(event);
              }
            }
            return gamepads.TakeControls(GamepadUseOf(game));
          }) {
      REQUIRE(SDL_Init(SDL_INIT_GAMEPAD));
      PlugIn();
    }
    ~PaddedGame() {
      pad.reset();
      SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    }
    PaddedGame(const PaddedGame&) = delete;
    PaddedGame& operator=(const PaddedGame&) = delete;
    PaddedGame(PaddedGame&&) = delete;
    PaddedGame& operator=(PaddedGame&&) = delete;

    void Tap(SDL_GamepadButton button, int wait = 2) {
      Press(button);
      Tick(wait);
    }

    // Down for a tick, then up.
    void Press(SDL_GamepadButton button) {
      pad->Set(button, true);
      Tick();
      pad->Set(button, false);
    }

    void Unplug() {
      pad.reset();
    }

    void PlugIn() {
      pad = std::make_unique<MadeGamepad>();
      made = pad->Id();
    }

    void GoToPractice() {
      GoToRace(
          MenuScreen::Choice::PRACTICE,
          [this] { Press(SDL_GAMEPAD_BUTTON_SOUTH); },
          [this] { Press(SDL_GAMEPAD_BUTTON_DPAD_RIGHT); });
    }

  private:
    Gamepads gamepads;
    std::unique_ptr<MadeGamepad> pad;
    SDL_JoystickID made = 0;
  };

  // A game played with a keyboard's controls, every course with a replay.
  class KeyedGame : public ace::tests::DrivenGame {
  public:
    KeyedGame()
        : DrivenGame(
              [this](const Game& /*game*/) { return std::exchange(held, {}); },
              ace::game::CourseSet{}.set()) {}

    void Press(Control control) {
      held = {control};
      Tick();
    }

    void GoTo(MenuScreen::Choice mode) {
      GoToRace(
          mode, [this] { Press(Control::BUTTON); },
          [this] { Press(Control::RIGHT); });
    }

  private:
    ControlSet held;
  };

}  // namespace

TEST_CASE("there is a way back from everywhere but the start") {
  KeyedGame played;
  CHECK(!HasWayBack(played.game));
  while (!played.IsInMenu()) {
    played.Tick();
  }
  // The title comes when its doors are open.
  CHECK(!HasWayBack(played.game));
  played.Tick(60);
  CHECK(!HasWayBack(played.game));
  const auto goOn = [&] { played.Press(Control::BUTTON); };
  played.GoOnPage(goOn);
  CHECK(HasWayBack(played.game));
  played.GoOnPage(goOn);
  CHECK(HasWayBack(played.game));
  played.GoOnPage(goOn);
  played.GoOnPage(goOn);
  // Also while the doors close, when it does nothing.
  CHECK(HasWayBack(played.game));
  played.WaitFor(RaceScreen::Phase::RACE);
  CHECK(HasWayBack(played.game));
}

TEST_CASE("in a replay a gamepad and fingers only pause it") {
  KeyedGame played;
  played.GoTo(MenuScreen::Choice::REPLAY);
  REQUIRE(played.game.Setup().mode == RaceMode::REPLAY);
  for (const RaceScreen::Phase phase :
       {RaceScreen::Phase::FLY_BY, RaceScreen::Phase::RACE}) {
    played.WaitFor(phase);
    const Gamepads::Use pad = GamepadUseOf(played.game);
    CHECK(!pad.isRacing);
    CHECK(!pad.nextView);
    CHECK(pad.canPause == (phase == RaceScreen::Phase::RACE));
    const Touches::Use touch = TouchUseOf(played.game);
    CHECK(!touch.isDriving);
    CHECK(!touch.canPause);
  }
}

TEST_CASE("in a race the player drives, the gamepad looks around too") {
  KeyedGame played;
  played.GoTo(MenuScreen::Choice::PRACTICE);
  CHECK(GamepadUseOf(played.game).nextView);
  CHECK(!GamepadUseOf(played.game).isRacing);
  played.WaitFor(RaceScreen::Phase::RACE);
  const Gamepads::Use use = GamepadUseOf(played.game);
  CHECK(use.isRacing);
  CHECK(use.canPause);
  CHECK(use.nextView == Control::VIEW_3);
}

TEST_CASE("Y goes back in the menu") {
  PaddedGame played;
  constexpr int PAGE = 45;
  while (!played.IsInMenu()) {
    played.Tap(SDL_GAMEPAD_BUTTON_SOUTH, 5);
  }
  played.Tick(60);
  played.Tap(SDL_GAMEPAD_BUTTON_START, PAGE);
  played.Tap(SDL_GAMEPAD_BUTTON_SOUTH, PAGE);
  CHECK(std::get<MenuScreen>(played.game.CurrentScreen()).CurrentPage() ==
        MenuScreen::Page::MACHINES);
  played.Tap(SDL_GAMEPAD_BUTTON_NORTH, PAGE);
  CHECK(std::get<MenuScreen>(played.game.CurrentScreen()).CurrentPage() ==
        MenuScreen::Page::MODES);
}

TEST_CASE("a race is driven, looked at and paused by a gamepad alone") {
  PaddedGame played;
  played.GoToPractice();
  REQUIRE(played.game.Setup().mode == RaceMode::PRACTICE);

  SECTION("the four views in turn, from the second") {
    played.WaitFor(RaceScreen::Phase::RACE);
    for (const int view : {2, 3, 0, 1}) {
      played.Tap(SDL_GAMEPAD_BUTTON_NORTH);
      CHECK(played.Race().PickedView() == view);
      CHECK(played.Race().CurrentPhase() == RaceScreen::Phase::RACE);
    }
  }
  SECTION("gone in the race, it pauses, and goes on with it when it is back") {
    played.WaitFor(RaceScreen::Phase::RACE);
    played.Unplug();
    played.Tick(2);
    CHECK(played.Race().CurrentPhase() == RaceScreen::Phase::PAUSE);
    played.PlugIn();
    played.Tick(5);
    CHECK(played.Race().CurrentPhase() == RaceScreen::Phase::PAUSE);
    played.Tap(SDL_GAMEPAD_BUTTON_START);
    CHECK(played.Race().CurrentPhase() == RaceScreen::Phase::RACE);
  }
  SECTION("gone in the fly-by, the race begins with its pause") {
    played.Unplug();
    played.Tick(5);
    CHECK(played.Race().CurrentPhase() == RaceScreen::Phase::FLY_BY);
    played.WaitFor(RaceScreen::Phase::PAUSE);
  }
}
