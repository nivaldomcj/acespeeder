#pragma once

#include "game/Car.hpp"

#include <vector>

namespace ace::game {

  // A race that can be played back: what the player did, tick by tick.
  struct Replay {
    int machine = 0;
    // How long the race took.
    double seconds = 0.0;
    std::vector<CarInput> ticks;

    bool operator==(const Replay&) const = default;
  };

}  // namespace ace::game
