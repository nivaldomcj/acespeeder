#pragma once

#include "game/base/Fingerprint.hpp"
#include "game/car/Car.hpp"

#include <vector>

namespace ace::game {

  // A race that can be played back: what the player did, tick by tick.
  struct Replay {
    int machine = 0;
    // How long the race took.
    double seconds = 0.0;
    std::vector<CarInput> ticks;

    void AddTo(Fingerprint& fingerprint) const {
      fingerprint.Add(machine);
      fingerprint.Add(seconds);
      for (const CarInput& input : ticks) {
        input.AddTo(fingerprint);
      }
      fingerprint.Add(ticks.size());
    }

    bool operator==(const Replay&) const = default;
  };

}  // namespace ace::game
