#include "platform/input/Keyboard.hpp"

#include <catch2/catch_test_macros.hpp>

using ace::game::Control;
using ace::game::ControlSet;
using ace::platform::Keyboard;

namespace {

  SDL_Event KeyEvent(SDL_Scancode key, bool down, bool repeat = false) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = key;
    event.key.down = down;
    event.key.repeat = repeat;
    return event;
  }

  void Press(Keyboard& keyboard, SDL_Scancode key) {
    keyboard.HandleEvent(KeyEvent(key, true));
  }

  void LetGo(Keyboard& keyboard, SDL_Scancode key) {
    keyboard.HandleEvent(KeyEvent(key, false));
  }

}  // namespace

TEST_CASE("a held key counts in every tick until it is let go") {
  Keyboard keyboard;
  CHECK(keyboard.TakeControls() == ControlSet{});
  Press(keyboard, SDL_SCANCODE_LEFT);
  CHECK(keyboard.TakeControls() == ControlSet{Control::LEFT});
  Press(keyboard, SDL_SCANCODE_SPACE);
  CHECK(keyboard.TakeControls() == ControlSet{Control::LEFT, Control::BUTTON});
  LetGo(keyboard, SDL_SCANCODE_LEFT);
  CHECK(keyboard.TakeControls() == ControlSet{Control::BUTTON});
}

TEST_CASE("a phone's way back is a key like Backspace") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_AC_BACK);
  LetGo(keyboard, SDL_SCANCODE_AC_BACK);
  CHECK(keyboard.TakeControls() == ControlSet{Control::BACK});
}

TEST_CASE("Esc goes back like Backspace") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_ESCAPE);
  CHECK(keyboard.TakeControls() == ControlSet{Control::BACK});
  LetGo(keyboard, SDL_SCANCODE_ESCAPE);
  CHECK(keyboard.TakeControls() == ControlSet{});
}

TEST_CASE("a key tapped between two ticks counts for one") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_RETURN);
  LetGo(keyboard, SDL_SCANCODE_RETURN);
  CHECK(keyboard.TakeControls() == ControlSet{Control::BUTTON});
  CHECK(keyboard.TakeControls() == ControlSet{});
}

TEST_CASE("two keys for one control: either holds it") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_UP);
  Press(keyboard, SDL_SCANCODE_W);
  LetGo(keyboard, SDL_SCANCODE_UP);
  CHECK(keyboard.TakeControls() == ControlSet{Control::UP});
  CHECK(keyboard.TakeControls() == ControlSet{Control::UP});
  LetGo(keyboard, SDL_SCANCODE_W);
  CHECK(keyboard.TakeControls() == ControlSet{});
}

TEST_CASE("losing the focus lets go of every key") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_X);
  SDL_Event lost{};
  lost.type = SDL_EVENT_WINDOW_FOCUS_LOST;
  keyboard.HandleEvent(lost);
  CHECK(keyboard.TakeControls() == ControlSet{});
}

TEST_CASE("the repeats of a held key are no new presses") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_X);
  CHECK(keyboard.TakeControls() == ControlSet{Control::BUTTON});
  // Let go before the next tick, so it must not count any more.
  keyboard.HandleEvent(KeyEvent(SDL_SCANCODE_X, true, true));
  LetGo(keyboard, SDL_SCANCODE_X);
  CHECK(keyboard.TakeControls() == ControlSet{});
}

TEST_CASE("other keys do nothing") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_Q);
  Press(keyboard, SDL_SCANCODE_F5);
  CHECK(keyboard.TakeControls() == ControlSet{});
}
