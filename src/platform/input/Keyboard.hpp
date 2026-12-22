#pragma once

#include "game/base/Controls.hpp"

#include <SDL3/SDL.h>

#include <bitset>

namespace ace::platform {

  // The keys that work the game, the same as the original's.
  class Keyboard {
  public:
    void HandleEvent(const SDL_Event& event);

    // The controls for the next tick: the keys held down now, and those
    // pressed since the last call even if they are up again, which the
    // original would miss.
    game::ControlSet TakeControls();

  private:
    std::bitset<SDL_SCANCODE_COUNT> held;
    game::ControlSet tapped;
  };

}  // namespace ace::platform
