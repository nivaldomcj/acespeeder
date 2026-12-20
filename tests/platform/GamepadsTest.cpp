#include "platform/Gamepads.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

using ace::game::Control;
using ace::game::ControlSet;
using ace::platform::Gamepads;

namespace {

  constexpr SDL_JoystickID ONE = 1;
  constexpr SDL_JoystickID OTHER = 2;

  constexpr Gamepads::Use MENU;
  constexpr Gamepads::Use RACING{
      .canPause = true,
      .isRacing = true,
      .nextView = Control::VIEW_3,
  };

  SDL_Event ButtonEvent(SDL_JoystickID pad, SDL_GamepadButton button,
                        bool down) {
    SDL_Event event{};
    event.type =
        down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
    event.gbutton.which = pad;
    event.gbutton.button = static_cast<Uint8>(button);
    event.gbutton.down = down;
    return event;
  }

  SDL_Event AxisEvent(SDL_JoystickID pad, SDL_GamepadAxis axis, int value) {
    SDL_Event event{};
    event.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    event.gaxis.which = pad;
    event.gaxis.axis = static_cast<Uint8>(axis);
    event.gaxis.value = static_cast<Sint16>(value);
    return event;
  }

  SDL_Event PadEvent(Uint32 type, SDL_JoystickID pad) {
    SDL_Event event{};
    event.type = type;
    event.gdevice.which = pad;
    return event;
  }

}  // namespace

TEST_CASE("a gamepad's buttons push and go back in turn") {
  struct Known {
    SDL_GamepadButton button;
    Control control;
  };
  for (const Known& known : {
           Known{
               .button = SDL_GAMEPAD_BUTTON_SOUTH,
               .control = Control::BUTTON,
           },
           Known{.button = SDL_GAMEPAD_BUTTON_EAST, .control = Control::BACK},
           Known{.button = SDL_GAMEPAD_BUTTON_WEST, .control = Control::BUTTON},
           Known{
               .button = SDL_GAMEPAD_BUTTON_DPAD_LEFT,
               .control = Control::LEFT,
           },
           Known{.button = SDL_GAMEPAD_BUTTON_DPAD_UP, .control = Control::UP},
       }) {
    Gamepads gamepads;
    gamepads.HandleEvent(ButtonEvent(ONE, known.button, true));
    CHECK(gamepads.TakeControls(RACING) == ControlSet{known.control});
    CHECK(gamepads.TakeControls(RACING) == ControlSet{known.control});
    gamepads.HandleEvent(ButtonEvent(ONE, known.button, false));
    CHECK(gamepads.TakeControls(RACING) == ControlSet{});
    // A tap between two ticks counts for one.
    gamepads.HandleEvent(ButtonEvent(ONE, known.button, true));
    gamepads.HandleEvent(ButtonEvent(ONE, known.button, false));
    CHECK(gamepads.TakeControls(RACING) == ControlSet{known.control});
    CHECK(gamepads.TakeControls(RACING) == ControlSet{});
  }
}

TEST_CASE("the stick counts past half way, and the trigger pushes") {
  Gamepads gamepads;
  const auto lean = [&](SDL_GamepadAxis axis, int value) {
    gamepads.HandleEvent(AxisEvent(ONE, axis, value));
    return gamepads.TakeControls(RACING);
  };
  CHECK(lean(SDL_GAMEPAD_AXIS_LEFTX, -15'000) == ControlSet{});
  CHECK(lean(SDL_GAMEPAD_AXIS_LEFTX, -20'000) == ControlSet{Control::LEFT});
  CHECK(lean(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32'000) ==
        ControlSet{Control::LEFT, Control::BUTTON});
  // Straight over to the other side.
  CHECK(lean(SDL_GAMEPAD_AXIS_LEFTX, 32'767) ==
        ControlSet{Control::RIGHT, Control::BUTTON});
  CHECK(lean(SDL_GAMEPAD_AXIS_LEFTY, -32'768) ==
        ControlSet{Control::RIGHT, Control::UP, Control::BUTTON});
  static_cast<void>(lean(SDL_GAMEPAD_AXIS_LEFTY, 0));
  static_cast<void>(lean(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0));
  // A thumb that trembles at half way counts once.
  CHECK(lean(SDL_GAMEPAD_AXIS_LEFTX, 16'000) == ControlSet{Control::RIGHT});
  CHECK(lean(SDL_GAMEPAD_AXIS_LEFTX, 14'000) == ControlSet{});
  CHECK(lean(SDL_GAMEPAD_AXIS_LEFTX, 16'000) == ControlSet{});
  CHECK(lean(SDL_GAMEPAD_AXIS_LEFTX, 0) == ControlSet{});
}

TEST_CASE("Y picks the next view in a race and goes back elsewhere") {
  Gamepads gamepads;
  for (const Gamepads::Use& use : {RACING, MENU}) {
    gamepads.HandleEvent(ButtonEvent(ONE, SDL_GAMEPAD_BUTTON_NORTH, true));
    CHECK(gamepads.TakeControls(use) ==
          ControlSet{use.nextView.value_or(Control::BACK)});
    // Held, it doesn't run through the views.
    CHECK(gamepads.TakeControls(use) == ControlSet{});
    gamepads.HandleEvent(ButtonEvent(ONE, SDL_GAMEPAD_BUTTON_NORTH, false));
    CHECK(gamepads.TakeControls(use) == ControlSet{});
  }
}

TEST_CASE("Start pauses a race and goes on elsewhere") {
  Gamepads gamepads;
  gamepads.HandleEvent(ButtonEvent(ONE, SDL_GAMEPAD_BUTTON_START, true));
  CHECK(gamepads.TakeControls(MENU) == ControlSet{Control::BUTTON});
  CHECK(gamepads.TakeControls(RACING) == ControlSet{Control::BACK});
  gamepads.HandleEvent(ButtonEvent(ONE, SDL_GAMEPAD_BUTTON_START, false));
  CHECK(gamepads.TakeControls(RACING) == ControlSet{});
}

TEST_CASE("every gamepad works, and one that is gone lets go") {
  Gamepads gamepads;
  gamepads.HandleEvent(ButtonEvent(ONE, SDL_GAMEPAD_BUTTON_SOUTH, true));
  gamepads.HandleEvent(ButtonEvent(OTHER, SDL_GAMEPAD_BUTTON_DPAD_LEFT, true));
  CHECK(gamepads.TakeControls(RACING) ==
        ControlSet{Control::BUTTON, Control::LEFT});
  gamepads.HandleEvent(PadEvent(SDL_EVENT_GAMEPAD_REMOVED, ONE));
  CHECK(gamepads.TakeControls(RACING) == ControlSet{Control::LEFT});

  SDL_Event event{};
  event.type = SDL_EVENT_WINDOW_FOCUS_LOST;
  gamepads.HandleEvent(event);
  CHECK(gamepads.TakeControls(RACING) == ControlSet{});
}

TEST_CASE("a race pauses when the gamepad in use is gone") {
  Gamepads gamepads;
  const auto use = [&](SDL_JoystickID pad) {
    gamepads.HandleEvent(ButtonEvent(pad, SDL_GAMEPAD_BUTTON_SOUTH, true));
    gamepads.HandleEvent(ButtonEvent(pad, SDL_GAMEPAD_BUTTON_SOUTH, false));
    static_cast<void>(gamepads.TakeControls(RACING));
  };
  const auto remove = [&](SDL_JoystickID pad) {
    gamepads.HandleEvent(PadEvent(SDL_EVENT_GAMEPAD_REMOVED, pad));
  };
  use(OTHER);
  use(ONE);

  SECTION("once") {
    remove(ONE);
    CHECK(gamepads.TakeControls(RACING) == ControlSet{Control::BACK});
    CHECK(gamepads.TakeControls(RACING) == ControlSet{});
  }
  SECTION("also when it was only steered") {
    gamepads.HandleEvent(AxisEvent(OTHER, SDL_GAMEPAD_AXIS_LEFTX, 32'767));
    static_cast<void>(gamepads.TakeControls(RACING));
    remove(OTHER);
    CHECK(gamepads.TakeControls(RACING) == ControlSet{Control::BACK});
  }
  SECTION("but not when one is gone that lay beside it") {
    remove(OTHER);
    CHECK(gamepads.TakeControls(RACING) == ControlSet{});
  }
  SECTION("but not once the player has turned to something else") {
    SDL_Event event{};
    event.type = GENERATE(SDL_EVENT_KEY_DOWN, SDL_EVENT_FINGER_DOWN);
    // As SDL sends fingers when nothing else touches the screen.
    event.tfinger.touchID = SDL_MOUSE_TOUCHID;
    gamepads.HandleEvent(event);
    remove(ONE);
    CHECK(gamepads.TakeControls(RACING) == ControlSet{});
  }
  SECTION("and when that happened before it began") {
    remove(ONE);
    CHECK(gamepads.TakeControls(MENU) == ControlSet{});
    CHECK(gamepads.TakeControls(RACING) == ControlSet{Control::BACK});
  }
  SECTION("but not when the player has one in hand again by then") {
    remove(ONE);
    use(OTHER);
    CHECK(gamepads.TakeControls(RACING) == ControlSet{});
  }
  SECTION("also when another is switched on that nobody uses yet") {
    remove(ONE);
    gamepads.HandleEvent(PadEvent(SDL_EVENT_GAMEPAD_ADDED, 3));
    CHECK(gamepads.TakeControls(RACING) == ControlSet{Control::BACK});
  }
}
