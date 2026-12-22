#include "platform/input/Keyboard.hpp"

#include <algorithm>
#include <array>

namespace ace::platform {

  namespace {

    using game::Control;

    struct Key {
      SDL_Scancode scancode = SDL_SCANCODE_UNKNOWN;
      Control control = Control::UP;
    };

    // By their place on the keyboard, not by the letter on them.
    // Original: 0x410a20.
    constexpr std::array KEYS{
        Key{.scancode = SDL_SCANCODE_UP, .control = Control::UP},
        Key{.scancode = SDL_SCANCODE_KP_8, .control = Control::UP},
        Key{.scancode = SDL_SCANCODE_W, .control = Control::UP},
        Key{.scancode = SDL_SCANCODE_DOWN, .control = Control::DOWN},
        Key{.scancode = SDL_SCANCODE_KP_2, .control = Control::DOWN},
        Key{.scancode = SDL_SCANCODE_S, .control = Control::DOWN},
        Key{.scancode = SDL_SCANCODE_RIGHT, .control = Control::RIGHT},
        Key{.scancode = SDL_SCANCODE_KP_6, .control = Control::RIGHT},
        Key{.scancode = SDL_SCANCODE_D, .control = Control::RIGHT},
        Key{.scancode = SDL_SCANCODE_LEFT, .control = Control::LEFT},
        Key{.scancode = SDL_SCANCODE_KP_4, .control = Control::LEFT},
        Key{.scancode = SDL_SCANCODE_A, .control = Control::LEFT},
        Key{.scancode = SDL_SCANCODE_RETURN, .control = Control::BUTTON},
        Key{.scancode = SDL_SCANCODE_SPACE, .control = Control::BUTTON},
        Key{.scancode = SDL_SCANCODE_KP_ENTER, .control = Control::BUTTON},
        Key{.scancode = SDL_SCANCODE_X, .control = Control::BUTTON},
        Key{.scancode = SDL_SCANCODE_BACKSPACE, .control = Control::BACK},
        Key{.scancode = SDL_SCANCODE_LSHIFT, .control = Control::BACK},
        Key{.scancode = SDL_SCANCODE_RSHIFT, .control = Control::BACK},
        Key{.scancode = SDL_SCANCODE_LCTRL, .control = Control::BACK},
        Key{.scancode = SDL_SCANCODE_RCTRL, .control = Control::BACK},
        Key{.scancode = SDL_SCANCODE_Z, .control = Control::BACK},
        // Not a key of the original.
        Key{.scancode = SDL_SCANCODE_ESCAPE, .control = Control::BACK},
        // Android's way back, by a button or a swipe from the side.
        Key{.scancode = SDL_SCANCODE_AC_BACK, .control = Control::BACK},
        Key{.scancode = SDL_SCANCODE_F1, .control = Control::VIEW_1},
        Key{.scancode = SDL_SCANCODE_F2, .control = Control::VIEW_2},
        Key{.scancode = SDL_SCANCODE_F3, .control = Control::VIEW_3},
        Key{.scancode = SDL_SCANCODE_F4, .control = Control::VIEW_4},
    };

  }  // namespace

  void Keyboard::HandleEvent(const SDL_Event& event) {
    if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
      // The keys let go from now on are not reported.
      held.reset();
      tapped = {};
      return;
    }
    const bool isDown = event.type == SDL_EVENT_KEY_DOWN;
    if ((!isDown && event.type != SDL_EVENT_KEY_UP) || event.key.repeat) {
      return;
    }
    const auto* const key =
        std::ranges::find(KEYS, event.key.scancode, &Key::scancode);
    if (key == KEYS.end()) {
      return;
    }
    held.set(static_cast<std::size_t>(key->scancode), isDown);
    if (isDown) {
      tapped.Add(key->control);
    }
  }

  game::ControlSet Keyboard::TakeControls() {
    game::ControlSet controls = tapped;
    tapped = {};
    for (const Key& key : KEYS) {
      if (held.test(static_cast<std::size_t>(key.scancode))) {
        controls.Add(key.control);
      }
    }
    return controls;
  }

}  // namespace ace::platform
