#include "platform/input/Keyboard.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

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

    // Not a key of the original, whose F keys a laptop often gives only
    // together with another one.
    constexpr SDL_Scancode NEXT_VIEW = SDL_SCANCODE_C;

    // Unlike in the original, where up and down do nothing in a race, W
    // pushes there and the keys for down brake.
    Control ControlOf(const Key& key, const Keyboard::Use& use) {
      if (use.isRace && key.scancode == SDL_SCANCODE_W) {
        return Control::BUTTON;
      }
      if (use.isRace && key.control == Control::DOWN) {
        return Control::BRAKE;
      }
      return key.control;
    }

    // Whether a key does something in this use.
    bool Works(const Key& key, const Keyboard::Use& use) {
      switch (ControlOf(key, use)) {
        case Control::BACK:
          return !use.isRace || key.scancode == SDL_SCANCODE_ESCAPE ||
                 key.scancode == SDL_SCANCODE_AC_BACK;
        case Control::BUTTON:
          return !use.isWatching;
        default:
          return true;
      }
    }

  }  // namespace

  bool IsCounterKey(const SDL_Event& event) {
    // By its letter: that is how one is told of it.
    return event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
           event.key.key == SDLK_D && (event.key.mod & SDL_KMOD_CTRL) != 0;
  }

  void Keyboard::HandleEvent(const SDL_Event& event) {
    if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
      // The keys let go from now on are not reported.
      held.reset();
      tapped.reset();
      return;
    }
    const bool isDown = event.type == SDL_EVENT_KEY_DOWN;
    if ((!isDown && event.type != SDL_EVENT_KEY_UP) || event.key.repeat ||
        IsCounterKey(event)) {
      return;
    }
    if (event.key.scancode == NEXT_VIEW) {
      if (isDown) {
        tapped.set(static_cast<std::size_t>(NEXT_VIEW));
      }
      return;
    }
    const auto* const key =
        std::ranges::find(KEYS, event.key.scancode, &Key::scancode);
    if (key == KEYS.end()) {
      return;
    }
    const auto place = static_cast<std::size_t>(key->scancode);
    held.set(place, isDown);
    if (isDown) {
      tapped.set(place);
    }
  }

  game::ControlSet Keyboard::TakeControls(const Use& use) {
    game::ControlSet controls;
    for (const Key& key : KEYS) {
      const auto place = static_cast<std::size_t>(key.scancode);
      if (!Works(key, use)) {
        held.reset(place);
      } else if (held.test(place) || tapped.test(place)) {
        controls.Add(ControlOf(key, use));
      }
    }
    // Held down it does no more: each view is followed by the next.
    if (use.nextView && tapped.test(static_cast<std::size_t>(NEXT_VIEW))) {
      controls.Add(*use.nextView);
    }
    tapped.reset();
    return controls;
  }

}  // namespace ace::platform
