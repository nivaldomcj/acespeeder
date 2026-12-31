#include "platform/MadeGamepad.hpp"
#include "platform/input/Gamepads.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <memory>

using ace::game::Control;
using ace::game::ControlSet;
using ace::game::Motors;
using ace::platform::Gamepads;
using ace::tests::MadeGamepad;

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

TEST_CASE("Select, which shows the counter, does nothing in the game") {
  Gamepads gamepads;
  gamepads.HandleEvent(ButtonEvent(ONE, SDL_GAMEPAD_BUTTON_BACK, true));
  CHECK(gamepads.TakeControls(RACING) == ControlSet{});
  CHECK(gamepads.TakeControls(MENU) == ControlSet{});
  // The left shoulder still goes back.
  gamepads.HandleEvent(
      ButtonEvent(ONE, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, true));
  CHECK(gamepads.TakeControls(MENU) == ControlSet{Control::BACK});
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

TEST_CASE("the left trigger brakes, and so does down without steering") {
  Gamepads gamepads;
  const auto lean = [&](SDL_GamepadAxis axis, int value) {
    gamepads.HandleEvent(AxisEvent(ONE, axis, value));
  };
  lean(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 32'000);
  CHECK(gamepads.TakeControls(RACING) == ControlSet{Control::BRAKE});
  lean(SDL_GAMEPAD_AXIS_LEFTX, 32'000);
  CHECK(gamepads.TakeControls(RACING) ==
        ControlSet{Control::BRAKE, Control::RIGHT});
  lean(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0);
  CHECK(gamepads.TakeControls(RACING) == ControlSet{Control::RIGHT});
  // A thumb that steers often sinks a little.
  lean(SDL_GAMEPAD_AXIS_LEFTY, 20'000);
  CHECK(!gamepads.TakeControls(RACING).Has(Control::BRAKE));
  lean(SDL_GAMEPAD_AXIS_LEFTX, 0);
  CHECK(gamepads.TakeControls(RACING).Has(Control::BRAKE));
  // In the menu it only goes down.
  CHECK(gamepads.TakeControls(MENU) == ControlSet{Control::DOWN});
  lean(SDL_GAMEPAD_AXIS_LEFTY, 0);
  gamepads.HandleEvent(ButtonEvent(ONE, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true));
  CHECK(gamepads.TakeControls(RACING).Has(Control::BRAKE));
  gamepads.HandleEvent(ButtonEvent(ONE, SDL_GAMEPAD_BUTTON_DPAD_LEFT, true));
  CHECK(!gamepads.TakeControls(RACING).Has(Control::BRAKE));
  // Another gamepad has a thumb of its own.
  gamepads.HandleEvent(ButtonEvent(OTHER, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true));
  CHECK(gamepads.TakeControls(RACING).Has(Control::BRAKE));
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

namespace {

  // Two gamepads that SDL makes up, both plugged in.
  class TwoGamepads {
  public:
    TwoGamepads() {
      REQUIRE(SDL_Init(SDL_INIT_GAMEPAD));
      one = std::make_unique<MadeGamepad>();
      other = std::make_unique<MadeGamepad>();
      for (const auto* const pad : {one.get(), other.get()}) {
        gamepads.HandleEvent(PadEvent(SDL_EVENT_GAMEPAD_ADDED, pad->Id()));
      }
    }
    ~TwoGamepads() {
      gamepads = {};
      one.reset();
      other.reset();
      SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    }
    TwoGamepads(const TwoGamepads&) = delete;
    TwoGamepads& operator=(const TwoGamepads&) = delete;
    TwoGamepads(TwoGamepads&&) = delete;
    TwoGamepads& operator=(TwoGamepads&&) = delete;

    void PlayWith(const MadeGamepad& pad) {
      gamepads.HandleEvent(
          ButtonEvent(pad.Id(), SDL_GAMEPAD_BUTTON_SOUTH, true));
    }

    Gamepads gamepads;
    std::unique_ptr<MadeGamepad> one;
    std::unique_ptr<MadeGamepad> other;
  };

}  // namespace

TEST_CASE("only the gamepad in use vibrates") {
  TwoGamepads pads;
  constexpr Motors HARD{.strong = 1.0f, .light = 0.5f};
  // Nobody has touched one yet.
  pads.gamepads.Vibrate(HARD);
  CHECK(pads.one->IsStill());
  CHECK(pads.other->IsStill());

  pads.PlayWith(*pads.one);
  pads.gamepads.Vibrate(HARD);
  CHECK(pads.one->Strong() == 0xFFFF);
  CHECK(pads.one->Light() == 0x7FFF);
  CHECK(pads.other->IsStill());

  SECTION("another one taken up takes it over") {
    pads.PlayWith(*pads.other);
    pads.gamepads.Vibrate(HARD);
    CHECK(pads.one->IsStill());
    CHECK(pads.other->Strong() == 0xFFFF);
  }
  SECTION("the keyboard ends it") {
    SDL_Event key{};
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.scancode = SDL_SCANCODE_UP;
    pads.gamepads.HandleEvent(key);
    pads.gamepads.Vibrate(HARD);
    CHECK(pads.one->IsStill());
  }
  SECTION("nothing more to feel ends it") {
    pads.gamepads.Vibrate({});
    CHECK(pads.one->IsStill());
  }
  SECTION("unplugged, it is simply gone") {
    pads.gamepads.HandleEvent(
        PadEvent(SDL_EVENT_GAMEPAD_REMOVED, pads.one->Id()));
    pads.one.reset();
    pads.gamepads.Vibrate(HARD);
    CHECK(pads.other->IsStill());
  }
  SECTION("a game that stops ends it by itself") {
    // SDL looks at the time whenever it asks the gamepads for news.
    const Uint64 start = SDL_GetTicks();
    while (!pads.one->IsStill() && SDL_GetTicks() - start < 2000) {
      SDL_Delay(5);
      SDL_UpdateJoysticks();
    }
    CHECK(pads.one->IsStill());
    CHECK(SDL_GetTicks() - start < 300);
  }
}
