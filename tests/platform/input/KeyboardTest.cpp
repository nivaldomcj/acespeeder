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

  constexpr Keyboard::Use MENU;
  constexpr Keyboard::Use RACE{.isRace = true};
  constexpr Keyboard::Use REPLAY{.isRace = true, .isWatching = true};

  void Press(Keyboard& keyboard, SDL_Scancode key) {
    keyboard.HandleEvent(KeyEvent(key, true));
  }

  void LetGo(Keyboard& keyboard, SDL_Scancode key) {
    keyboard.HandleEvent(KeyEvent(key, false));
  }

}  // namespace

TEST_CASE("a held key counts in every tick until it is let go") {
  Keyboard keyboard;
  CHECK(keyboard.TakeControls(MENU) == ControlSet{});
  Press(keyboard, SDL_SCANCODE_LEFT);
  CHECK(keyboard.TakeControls(MENU) == ControlSet{Control::LEFT});
  Press(keyboard, SDL_SCANCODE_SPACE);
  CHECK(keyboard.TakeControls(MENU) ==
        ControlSet{Control::LEFT, Control::BUTTON});
  LetGo(keyboard, SDL_SCANCODE_LEFT);
  CHECK(keyboard.TakeControls(MENU) == ControlSet{Control::BUTTON});
}

TEST_CASE("a phone's way back is a key like Backspace") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_AC_BACK);
  LetGo(keyboard, SDL_SCANCODE_AC_BACK);
  CHECK(keyboard.TakeControls(MENU) == ControlSet{Control::BACK});
}

TEST_CASE("Esc goes back like Backspace") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_ESCAPE);
  CHECK(keyboard.TakeControls(MENU) == ControlSet{Control::BACK});
  LetGo(keyboard, SDL_SCANCODE_ESCAPE);
  CHECK(keyboard.TakeControls(MENU) == ControlSet{});
}

TEST_CASE("Ctrl is no key of the game, and D with it doesn't steer") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_SPACE);
  Press(keyboard, SDL_SCANCODE_LCTRL);
  Press(keyboard, SDL_SCANCODE_RCTRL);
  SDL_Event d = KeyEvent(SDL_SCANCODE_D, true);
  d.key.key = SDLK_D;
  d.key.mod = SDL_KMOD_LCTRL;
  keyboard.HandleEvent(d);
  for (const Keyboard::Use& use : {MENU, RACE}) {
    CHECK(keyboard.TakeControls(use) == ControlSet{Control::BUTTON});
  }
  LetGo(keyboard, SDL_SCANCODE_LCTRL);
  LetGo(keyboard, SDL_SCANCODE_D);
  CHECK(keyboard.TakeControls(MENU) == ControlSet{Control::BUTTON});
  // D alone steers, as ever.
  d.key.mod = SDL_KMOD_NONE;
  keyboard.HandleEvent(d);
  CHECK(keyboard.TakeControls(RACE) ==
        ControlSet{Control::RIGHT, Control::BUTTON});
}

TEST_CASE("in a race only Esc goes back, in the menu other keys too") {
  for (const SDL_Scancode key : {
           SDL_SCANCODE_ESCAPE,
           SDL_SCANCODE_AC_BACK,
           SDL_SCANCODE_BACKSPACE,
           SDL_SCANCODE_LSHIFT,
           SDL_SCANCODE_RSHIFT,
           SDL_SCANCODE_Z,
       }) {
    CAPTURE(key);
    Keyboard keyboard;
    Press(keyboard, key);
    CHECK(keyboard.TakeControls(MENU) == ControlSet{Control::BACK});
    LetGo(keyboard, key);
    // A phone's own way back is its Esc.
    const bool isEsc =
        key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_AC_BACK;
    for (const Keyboard::Use& use : {RACE, REPLAY}) {
      Press(keyboard, key);
      LetGo(keyboard, key);
      CHECK(keyboard.TakeControls(use) ==
            (isEsc ? ControlSet{Control::BACK} : ControlSet{}));
    }
    CHECK(keyboard.TakeControls(MENU) == ControlSet{});
  }
}

TEST_CASE("W pushes in a race, and goes up in the menu") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_W);
  Press(keyboard, SDL_SCANCODE_A);
  CHECK(keyboard.TakeControls(MENU) == ControlSet{Control::UP, Control::LEFT});
  CHECK(keyboard.TakeControls(RACE) ==
        ControlSet{Control::BUTTON, Control::LEFT});
  LetGo(keyboard, SDL_SCANCODE_A);
  // Like the button's other keys, it has to be pressed again after a replay.
  CHECK(keyboard.TakeControls(REPLAY) == ControlSet{});
  CHECK(keyboard.TakeControls(RACE) == ControlSet{});
  LetGo(keyboard, SDL_SCANCODE_W);
  // The other keys for up don't push.
  Press(keyboard, SDL_SCANCODE_UP);
  Press(keyboard, SDL_SCANCODE_KP_8);
  CHECK(keyboard.TakeControls(RACE) == ControlSet{Control::UP});
}

TEST_CASE("the keys for down brake in a race") {
  for (const SDL_Scancode key :
       {SDL_SCANCODE_S, SDL_SCANCODE_DOWN, SDL_SCANCODE_KP_2}) {
    CAPTURE(key);
    Keyboard keyboard;
    Press(keyboard, key);
    CHECK(keyboard.TakeControls(MENU) == ControlSet{Control::DOWN});
    CHECK(keyboard.TakeControls(RACE) == ControlSet{Control::BRAKE});
    Press(keyboard, SDL_SCANCODE_W);
    Press(keyboard, SDL_SCANCODE_D);
    CHECK(keyboard.TakeControls(RACE) ==
          ControlSet{Control::BRAKE, Control::BUTTON, Control::RIGHT});
  }
}

TEST_CASE("the button's keys do nothing while a replay runs") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_RETURN);
  Press(keyboard, SDL_SCANCODE_ESCAPE);
  CHECK(keyboard.TakeControls(REPLAY) == ControlSet{Control::BACK});
  LetGo(keyboard, SDL_SCANCODE_ESCAPE);
  // Still held in the pause that Esc began, Enter doesn't end it: it has to
  // be pressed again.
  CHECK(keyboard.TakeControls(RACE) == ControlSet{});
  LetGo(keyboard, SDL_SCANCODE_RETURN);
  Press(keyboard, SDL_SCANCODE_RETURN);
  CHECK(keyboard.TakeControls(RACE) == ControlSet{Control::BUTTON});
}

TEST_CASE("a key tapped between two ticks counts for one") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_RETURN);
  LetGo(keyboard, SDL_SCANCODE_RETURN);
  CHECK(keyboard.TakeControls(MENU) == ControlSet{Control::BUTTON});
  CHECK(keyboard.TakeControls(MENU) == ControlSet{});
}

TEST_CASE("two keys for one control: either holds it") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_UP);
  Press(keyboard, SDL_SCANCODE_W);
  LetGo(keyboard, SDL_SCANCODE_UP);
  CHECK(keyboard.TakeControls(MENU) == ControlSet{Control::UP});
  CHECK(keyboard.TakeControls(MENU) == ControlSet{Control::UP});
  LetGo(keyboard, SDL_SCANCODE_W);
  CHECK(keyboard.TakeControls(MENU) == ControlSet{});
}

TEST_CASE("losing the focus lets go of every key") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_X);
  SDL_Event lost{};
  lost.type = SDL_EVENT_WINDOW_FOCUS_LOST;
  keyboard.HandleEvent(lost);
  CHECK(keyboard.TakeControls(MENU) == ControlSet{});
}

TEST_CASE("the repeats of a held key are no new presses") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_X);
  CHECK(keyboard.TakeControls(MENU) == ControlSet{Control::BUTTON});
  // Let go before the next tick, so it must not count any more.
  keyboard.HandleEvent(KeyEvent(SDL_SCANCODE_X, true, true));
  LetGo(keyboard, SDL_SCANCODE_X);
  CHECK(keyboard.TakeControls(MENU) == ControlSet{});
}

TEST_CASE("other keys do nothing") {
  Keyboard keyboard;
  Press(keyboard, SDL_SCANCODE_Q);
  Press(keyboard, SDL_SCANCODE_F5);
  CHECK(keyboard.TakeControls(MENU) == ControlSet{});
}

TEST_CASE("C goes on to the next view, once for each press") {
  Keyboard keyboard;
  const Keyboard::Use race{.isRace = true, .nextView = Control::VIEW_3};
  Press(keyboard, SDL_SCANCODE_C);
  CHECK(keyboard.TakeControls(race) == ControlSet{Control::VIEW_3});
  // Held down it must not run through all of them.
  CHECK(keyboard.TakeControls({.isRace = true, .nextView = Control::VIEW_4}) ==
        ControlSet{});
  LetGo(keyboard, SDL_SCANCODE_C);
  CHECK(keyboard.TakeControls(race) == ControlSet{});
  // Where there is none it does nothing, and doesn't count later.
  Press(keyboard, SDL_SCANCODE_C);
  CHECK(keyboard.TakeControls(MENU) == ControlSet{});
  CHECK(keyboard.TakeControls(race) == ControlSet{});
}
