#pragma once

#include "game/base/Fingerprint.hpp"
#include "game/car/Car.hpp"
#include "game/course/RaceSetup.hpp"

#include <vector>

namespace ace::game {

  // A race that can be played back: what the player did, tick by tick.
  struct Replay {
    int machine = 0;
    // How long the race took.
    double seconds = 0.0;
    // How the machine steered (CarState::steeringPercent): with another
    // steering the same keys would lead somewhere else.
    int steeringPercent = ORIGINAL_STEERING;
    std::vector<CarInput> ticks;

    void AddTo(Fingerprint& fingerprint) const {
      fingerprint.Add(machine);
      fingerprint.Add(seconds);
      fingerprint.Add(steeringPercent);
      for (const CarInput& input : ticks) {
        input.AddTo(fingerprint);
      }
      fingerprint.Add(ticks.size());
    }

    bool operator==(const Replay&) const = default;
  };

}  // namespace ace::game
