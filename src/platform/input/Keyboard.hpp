#pragma once

#include "game/base/Controls.hpp"

#include <SDL3/SDL.h>

#include <bitset>
#include <optional>

namespace ace::platform {

  // Ctrl and D pressed down, which are for the counter of pictures.
  bool IsCounterKey(const SDL_Event& event);

  // The keys that work the game: the original's but for Ctrl, and Esc and C.
  // In a race W, which goes up there, is one of the button's keys, and those
  // for down brake.
  class Keyboard {
  public:
    // What the keys do on the screen the game is on.
    struct Use {
      // In a race or a replay only Esc goes back, which pauses it, W is the
      // button, and down is the brake.
      bool isRace = false;
      // While a replay the player picked runs, the button's keys do nothing.
      bool isWatching = false;
      // What C does in a race: it picks the view after the one there is.
      std::optional<game::Control> nextView;

      bool operator==(const Use&) const = default;
    };

    void HandleEvent(const SDL_Event& event);

    // The controls for the next tick: the keys held down now, and those
    // pressed since the last call even if they are up again, which the
    // original would miss. A key that does nothing in this use has to be
    // pressed again to count in another one.
    game::ControlSet TakeControls(const Use& use);

  private:
    using Keys = std::bitset<SDL_SCANCODE_COUNT>;

    Keys held;
    Keys tapped;
  };

}  // namespace ace::platform
