#include "app/DrivenGame.hpp"
#include "app/input/InputUse.hpp"
#include "platform/MadeGamepad.hpp"

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <memory>
#include <optional>
#include <utility>
#include <variant>

using ace::app::Feel;
using ace::app::GamepadUseOf;
using ace::app::HasWayBack;
using ace::app::KeyboardUseOf;
using ace::app::TouchUseOf;
using ace::app::WaitsForFocus;
using ace::game::Control;
using ace::game::ControlSet;
using ace::game::Game;
using ace::game::MenuScreen;
using ace::game::Motors;
using ace::game::RaceMode;
using ace::game::RaceScreen;
using ace::game::SaveData;
using ace::game::Sound;
using ace::game::Vibration;
using ace::platform::Gamepads;
using ace::platform::Keyboard;
using ace::platform::Touches;
using ace::tests::MadeGamepad;

namespace {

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

    void Hold(SDL_GamepadButton button, bool isDown) const {
      pad->Set(button, isDown);
    }

    void Vibrate(const Motors& motors) {
      gamepads.Vibrate(motors);
    }

    [[nodiscard]] const MadeGamepad& Pad() const {
      return *pad;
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
    explicit KeyedGame(const SaveData& save = {})
        : DrivenGame(
              [this](const Game& /*game*/) { return std::exchange(held, {}); },
              ace::game::CourseSet{}.set(), save) {}

    void Press(Control control) {
      Hold({control});
    }

    // For one tick.
    void Hold(const ControlSet& controls) {
      held = controls;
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

TEST_CASE("only a race and the way out go on without the focus") {
  KeyedGame played;
  // The opening.
  CHECK(WaitsForFocus(played.game));
  while (!played.IsInMenu()) {
    played.Tick();
  }
  CHECK(WaitsForFocus(played.game));
  SECTION("a race pauses by itself") {
    played.GoTo(MenuScreen::Choice::PRACTICE);
    CHECK(!WaitsForFocus(played.game));
    played.Hold({Control::PAUSE});
    CHECK(played.Race().CurrentPhase() == RaceScreen::Phase::PAUSE);
    // Back with the focus, it stays so until the player goes on.
    played.Hold({});
    played.Tick(100);
    CHECK(played.Race().CurrentPhase() == RaceScreen::Phase::PAUSE);
    played.Press(Control::BUTTON);
    CHECK(played.Race().CurrentPhase() == RaceScreen::Phase::FLY_BY);
  }
  SECTION("the doors shut and the game ends") {
    played.Tick(60);
    played.GoOnPage([&] { played.Press(Control::BUTTON); });
    played.Press(Control::LEFT);
    played.Tick(15);
    played.Press(Control::BUTTON);
    REQUIRE(played.game.IsLeaving());
    CHECK(!WaitsForFocus(played.game));
  }
}

TEST_CASE("fingers know which answer of the menu's question is chosen") {
  KeyedGame played;
  while (!played.IsInMenu()) {
    played.Tick();
  }
  played.Tick(60);
  const auto press = [&played](Control control) {
    played.Press(control);
    played.Tick(50);
  };
  press(Control::BUTTON);
  // Settings are the last but one.
  press(Control::LEFT);
  press(Control::LEFT);
  press(Control::BUTTON);
  press(Control::UP);
  CHECK(!TouchUseOf(played.game).answer);
  press(Control::BUTTON);
  CHECK(TouchUseOf(played.game).answer == Control::RIGHT);
  CHECK(TouchUseOf(played.game).goesBack);
  press(Control::LEFT);
  CHECK(TouchUseOf(played.game).answer == Control::LEFT);
  press(Control::BACK);
  CHECK(!TouchUseOf(played.game).answer);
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

TEST_CASE("the keyboard knows a race, and a replay while it runs") {
  const auto mode =
      GENERATE(MenuScreen::Choice::PRACTICE, MenuScreen::Choice::REPLAY);
  KeyedGame played;
  CHECK(KeyboardUseOf(played.game) == Keyboard::Use{});
  played.GoTo(mode);
  // A replay picks its own views.
  const bool isReplay = mode == MenuScreen::Choice::REPLAY;
  const auto next = isReplay ? std::nullopt : std::optional(Control::VIEW_3);
  CHECK(KeyboardUseOf(played.game) ==
        Keyboard::Use{.isRace = true, .nextView = next});
  played.WaitFor(RaceScreen::Phase::RACE);
  const Keyboard::Use running{
      .isRace = true,
      .isWatching = isReplay,
      .nextView = next,
  };
  CHECK(KeyboardUseOf(played.game) == running);
  // In its pause the button picks what to do.
  played.Press(Control::BACK);
  REQUIRE(played.Race().CurrentPhase() == RaceScreen::Phase::PAUSE);
  CHECK(KeyboardUseOf(played.game) == Keyboard::Use{.isRace = true});
}

TEST_CASE("the button's keys work in a replay the attract mode shows") {
  KeyedGame played;
  while (!std::holds_alternative<RaceScreen>(played.game.CurrentScreen())) {
    played.Tick();
  }
  REQUIRE(played.game.Setup().mode == RaceMode::REPLAY);
  played.WaitFor(RaceScreen::Phase::RACE);
  CHECK(KeyboardUseOf(played.game) == Keyboard::Use{.isRace = true});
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
  // So does C on the keyboard.
  CHECK(KeyboardUseOf(played.game).nextView == Control::VIEW_3);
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

namespace {

  constexpr Motors STILL;

  // Drives into the left wall until it is hit, and returns what is felt.
  std::optional<Motors> HitWall(KeyedGame& played, Vibration& vibration) {
    for (int tick = 0; tick < 400; ++tick) {
      played.Hold({Control::BUTTON, Control::LEFT});
      const std::optional<Motors> felt = Feel(played.game, vibration);
      // What happens in the race, also when nobody hears it.
      if (played.Race().Sounds().Starts(Sound::CRASH)) {
        return felt;
      }
    }
    FAIL("the wall was never hit");
    return std::nullopt;
  }

}  // namespace

TEST_CASE("the player's own race is felt until its pause") {
  KeyedGame played;
  Vibration vibration;
  played.GoTo(MenuScreen::Choice::PRACTICE);
  played.WaitFor(RaceScreen::Phase::RACE);
  CHECK(HitWall(played, vibration).value_or(STILL) != STILL);
  played.Press(Control::BACK);
  REQUIRE(played.Race().CurrentPhase() == RaceScreen::Phase::PAUSE);
  CHECK(!Feel(played.game, vibration));
  // What the pause cut off does not come back.
  played.Tick();
  played.Press(Control::BACK);
  REQUIRE(played.Race().CurrentPhase() == RaceScreen::Phase::RACE);
  REQUIRE(!played.game.Sounds().Starts(Sound::CRASH));
  CHECK(Feel(played.game, vibration) == STILL);
}

TEST_CASE("the menu, the fly-by and what follows the goal are not felt") {
  KeyedGame played;
  const auto isFelt = [&] {
    // Whatever still ran would be cut off.
    ace::game::TickSounds explosion;
    explosion.Start(Sound::EXPLOSION);
    Vibration vibration;
    vibration.Follow(explosion);
    return Feel(played.game, vibration).has_value();
  };
  CHECK(!isFelt());
  played.GoTo(MenuScreen::Choice::PRACTICE);
  CHECK(!isFelt());
  played.WaitFor(RaceScreen::Phase::RACE);
  CHECK(isFelt());
  while (played.Race().CurrentPhase() == RaceScreen::Phase::RACE) {
    REQUIRE(played.Race().RaceTicks() < 5000);
    played.Hold({Control::BUTTON});
  }
  REQUIRE(played.Race().CurrentPhase() == RaceScreen::Phase::RESULTS);
  CHECK(!isFelt());
}

TEST_CASE("the explosion of the player's machine is felt after the race") {
  KeyedGame played;
  Vibration vibration;
  played.GoTo(MenuScreen::Choice::PRACTICE);
  played.WaitFor(RaceScreen::Phase::RACE);
  std::optional<Motors> felt;
  // Along the wall until its power is gone.
  while (played.Race().CurrentPhase() == RaceScreen::Phase::RACE) {
    REQUIRE(played.Race().RaceTicks() < 5000);
    played.Hold({Control::BUTTON, Control::LEFT});
    felt = Feel(played.game, vibration);
  }
  REQUIRE(played.Race().CurrentPhase() == RaceScreen::Phase::FAILURE);
  REQUIRE(played.game.Sounds().Starts(Sound::EXPLOSION));
  CHECK(felt == Motors{.strong = 1.0f, .light = 1.0f});
}

TEST_CASE("without the vibration of the settings nothing is felt") {
  SaveData save;
  save.options.vibration = false;
  KeyedGame played(save);
  Vibration vibration;
  played.GoTo(MenuScreen::Choice::PRACTICE);
  played.WaitFor(RaceScreen::Phase::RACE);
  CHECK(!HitWall(played, vibration));
}

TEST_CASE("without its sound effects the race is still felt") {
  SaveData save;
  save.options.soundEffects = false;
  KeyedGame played(save);
  Vibration vibration;
  played.GoTo(MenuScreen::Choice::PRACTICE);
  played.WaitFor(RaceScreen::Phase::RACE);
  CHECK(HitWall(played, vibration).value_or(STILL) != STILL);
  CHECK(!played.game.Sounds().Starts(Sound::CRASH));
}

TEST_CASE("a replay is seen and heard but not felt") {
  KeyedGame played;
  played.replayed = {.button = true, .left = true};
  Vibration vibration;
  played.GoTo(MenuScreen::Choice::REPLAY);
  played.WaitFor(RaceScreen::Phase::RACE);
  int crashes = 0;
  for (int tick = 0; tick < 200; ++tick) {
    played.Tick();
    CHECK(!Feel(played.game, vibration));
    crashes += played.game.Sounds().Starts(Sound::CRASH) ? 1 : 0;
  }
  CHECK(crashes > 0);
}

TEST_CASE("the gamepad that plays feels its race, and is still after it") {
  PaddedGame played;
  Vibration vibration;
  const auto tick = [&] {
    played.Tick();
    played.Vibrate(Feel(played.game, vibration).value_or(STILL));
  };
  played.GoToPractice();
  played.WaitFor(RaceScreen::Phase::RACE);
  played.Hold(SDL_GAMEPAD_BUTTON_SOUTH, true);
  played.Hold(SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
  for (int i = 0; i < 400 && played.Pad().IsStill(); ++i) {
    tick();
  }
  CHECK(!played.Pad().IsStill());
  played.Hold(SDL_GAMEPAD_BUTTON_START, true);
  tick();
  REQUIRE(played.Race().CurrentPhase() == RaceScreen::Phase::PAUSE);
  CHECK(played.Pad().IsStill());
}
