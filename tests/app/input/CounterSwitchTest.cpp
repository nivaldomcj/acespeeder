#include "app/input/CounterSwitch.hpp"
#include "platform/Fingers.hpp"
#include "platform/input/Touches.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstdint>

using ace::app::CounterSwitch;
using ace::platform::ButtonPlace;
using ace::platform::Touches;
using ace::tests::PHONE;
using ace::tests::PICTURE;

namespace {

  SDL_Event KeyDown(SDL_Keycode key, SDL_Keymod mod, bool repeat = false) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = key;
    event.key.mod = mod;
    event.key.down = true;
    event.key.repeat = repeat;
    return event;
  }

  SDL_Event PadButton(SDL_GamepadButton button, bool isDown) {
    SDL_Event event{};
    event.type =
        isDown ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
    event.gbutton.button = static_cast<Uint8>(button);
    event.gbutton.down = isDown;
    return event;
  }

  // Fingers that tap a phone, at times in milliseconds.
  class Phone {
  public:
    Phone() {
      touches.SetWindow(PHONE, PICTURE);
    }

    // Returns whether the counter kept the event for itself.
    bool Send(SDL_EventType type, SDL_FingerID finger, float x, float y) {
      SDL_Event event{};
      event.type = type;
      event.tfinger.timestamp = SDL_MS_TO_NS(now);
      event.tfinger.touchID = SDL_MOUSE_TOUCHID;
      event.tfinger.fingerID = finger;
      event.tfinger.x = x / PHONE.width;
      event.tfinger.y = y / PHONE.height;
      return counter.HandleEvent(event, touches);
    }

    // The same, of a tap.
    bool Tap(float x, float y, std::uint64_t after = 150) {
      now += after;
      constexpr SDL_FingerID FINGER = 7;
      const bool isKept = Send(SDL_EVENT_FINGER_DOWN, FINGER, x, y);
      CHECK_FALSE(Send(SDL_EVENT_FINGER_UP, FINGER, x, y));
      return isKept;
    }

    bool TapCorner(std::uint64_t after = 150) {
      const ButtonPlace& corner = touches.Layout().cornerLeft;
      return Tap(corner.left + corner.size / 2, corner.top + corner.size / 2,
                 after);
    }

    Touches touches{true};
    CounterSwitch counter;
    std::uint64_t now = 1000;
  };

}  // namespace

TEST_CASE("Ctrl and D show the counter and hide it again") {
  const Touches touches(false);
  CounterSwitch counter;
  const auto ctrl =
      static_cast<SDL_Keymod>(GENERATE(SDL_KMOD_LCTRL, SDL_KMOD_RCTRL));
  // Off at every start.
  CHECK_FALSE(counter.IsOn());
  // The keyboard gets to know of it too: D doesn't steer then.
  CHECK_FALSE(counter.HandleEvent(KeyDown(SDLK_D, ctrl), touches));
  CHECK(counter.IsOn());
  // A key that is held is no new press.
  counter.HandleEvent(KeyDown(SDLK_D, ctrl, true), touches);
  CHECK(counter.IsOn());
  counter.HandleEvent(KeyDown(SDLK_D, ctrl), touches);
  CHECK_FALSE(counter.IsOn());
}

TEST_CASE("neither D nor another key with Ctrl shows the counter") {
  const Touches touches(false);
  CounterSwitch counter;
  counter.HandleEvent(KeyDown(SDLK_D, SDL_KMOD_NONE), touches);
  counter.HandleEvent(KeyDown(SDLK_D, SDL_KMOD_LSHIFT), touches);
  counter.HandleEvent(KeyDown(SDLK_S, SDL_KMOD_LCTRL), touches);
  counter.HandleEvent(KeyDown(SDLK_LCTRL, SDL_KMOD_LCTRL), touches);
  CHECK_FALSE(counter.IsOn());
}

TEST_CASE("a gamepad's Select shows the counter and hides it again") {
  const Touches touches(false);
  CounterSwitch counter;
  for (const bool isOn : {true, false}) {
    counter.HandleEvent(PadButton(SDL_GAMEPAD_BUTTON_BACK, true), touches);
    CHECK(counter.IsOn() == isOn);
    counter.HandleEvent(PadButton(SDL_GAMEPAD_BUTTON_BACK, false), touches);
    CHECK(counter.IsOn() == isOn);
  }
  counter.HandleEvent(PadButton(SDL_GAMEPAD_BUTTON_START, true), touches);
  CHECK_FALSE(counter.IsOn());
}

TEST_CASE("four taps in the upper left corner show the counter, one hides it") {
  Phone phone;
  for (int tap = 1; tap <= 4; ++tap) {
    CAPTURE(tap);
    CHECK_FALSE(phone.counter.IsOn());
    // They still do what the corner does.
    CHECK_FALSE(phone.TapCorner());
  }
  CHECK(phone.counter.IsOn());
  // That one does nothing else.
  CHECK(phone.TapCorner());
  CHECK_FALSE(phone.counter.IsOn());
  // Four more, counted anew.
  for (int tap = 1; tap <= 3; ++tap) {
    CHECK_FALSE(phone.TapCorner());
  }
  CHECK_FALSE(phone.counter.IsOn());
  CHECK_FALSE(phone.TapCorner());
  CHECK(phone.counter.IsOn());
}

TEST_CASE("taps that come slowly, or elsewhere, don't show the counter") {
  Phone phone;
  // As one who changes the camera now and then.
  for (int tap = 0; tap < 12; ++tap) {
    CHECK_FALSE(phone.TapCorner(700));
  }
  CHECK_FALSE(phone.counter.IsOn());
  for (int tap = 0; tap < 12; ++tap) {
    CHECK_FALSE(phone.Tap(PHONE.width / 2, PHONE.height / 2));
    CHECK_FALSE(phone.Tap(PHONE.width - 60, 40));
  }
  CHECK_FALSE(phone.counter.IsOn());
  // The other thumb, which pushes, is no matter.
  for (int tap = 0; tap < 4; ++tap) {
    CHECK_FALSE(phone.TapCorner());
    CHECK_FALSE(phone.Tap(PHONE.width - 80, PHONE.height - 80, 50));
  }
  CHECK(phone.counter.IsOn());
  // Nor does it hide the counter.
  CHECK_FALSE(phone.Tap(PHONE.width - 80, PHONE.height - 80));
  CHECK(phone.counter.IsOn());
}

TEST_CASE("what one device shows another one hides") {
  Phone phone;
  phone.counter.HandleEvent(KeyDown(SDLK_D, SDL_KMOD_LCTRL), phone.touches);
  REQUIRE(phone.counter.IsOn());
  CHECK(phone.TapCorner());
  CHECK_FALSE(phone.counter.IsOn());
}

TEST_CASE("fingers that come down together are one tap") {
  Phone phone;
  // As in a gesture of the system's, with a whole hand.
  constexpr float X = 60.0f;
  constexpr float Y = 40.0f;
  const SDL_EventType end =
      GENERATE(SDL_EVENT_FINGER_UP, SDL_EVENT_FINGER_CANCELED);
  for (SDL_FingerID finger = 1; finger <= 5; ++finger) {
    CHECK_FALSE(phone.Send(SDL_EVENT_FINGER_DOWN, finger, X, Y));
  }
  CHECK_FALSE(phone.counter.IsOn());
  for (SDL_FingerID finger = 1; finger <= 5; ++finger) {
    // Lifted anywhere.
    CHECK_FALSE(phone.Send(end, finger, X + 300.0f, Y + 200.0f));
  }
  // One was, and three more are four.
  for (int tap = 0; tap < 3; ++tap) {
    CHECK_FALSE(phone.counter.IsOn());
    CHECK_FALSE(phone.TapCorner());
  }
  CHECK(phone.counter.IsOn());
}

TEST_CASE("a finger whose end nobody told of doesn't stay in the way") {
  Phone phone;
  CHECK_FALSE(phone.Send(SDL_EVENT_FINGER_DOWN, 3, 60.0f, 40.0f));
  SDL_Event lost{};
  lost.type =
      GENERATE(SDL_EVENT_WINDOW_FOCUS_LOST, SDL_EVENT_WILL_ENTER_BACKGROUND);
  CHECK_FALSE(phone.counter.HandleEvent(lost, phone.touches));
  phone.now += 5000;
  for (int tap = 0; tap < 4; ++tap) {
    CHECK_FALSE(phone.TapCorner());
  }
  CHECK(phone.counter.IsOn());
}

TEST_CASE("before the window is known no tap is in its corner") {
  // As while the start message shows.
  Phone phone;
  phone.touches = Touches(true);
  for (int tap = 0; tap < 8; ++tap) {
    CHECK_FALSE(phone.Tap(PHONE.width / 2, PHONE.height / 2));
  }
  CHECK_FALSE(phone.counter.IsOn());
}

TEST_CASE("a tap on the counter's text hides it, also beside the corner") {
  Phone phone;
  constexpr float X = PHONE.width * 0.3f;
  constexpr float Y = 20.0f;
  phone.counter.SetText({.right = 0.35f, .bottom = 0.1f});
  // Nothing is there while it is hidden.
  for (int tap = 0; tap < 5; ++tap) {
    CHECK_FALSE(phone.Tap(X, Y));
  }
  REQUIRE_FALSE(phone.counter.IsOn());
  for (int tap = 0; tap < 4; ++tap) {
    CHECK_FALSE(phone.TapCorner());
  }
  REQUIRE(phone.counter.IsOn());
  // Beside it and below it.
  CHECK_FALSE(phone.Tap(PHONE.width * 0.4f, Y));
  CHECK_FALSE(phone.Tap(X, PHONE.height * 0.5f));
  CHECK(phone.counter.IsOn());
  CHECK(phone.Tap(X, Y));
  CHECK_FALSE(phone.counter.IsOn());
}
