#pragma once

#include "game/base/Fingerprint.hpp"

#include <cstdint>

namespace ace::game {

  // The game's random numbers (the SplitMix64 generator): the same seed
  // gives the same numbers on every platform.
  class Random {
  public:
    explicit Random(std::uint64_t seed) : state(seed) {}

    std::uint64_t Next() {
      state += 0x9E3779B97F4A7C15U;
      std::uint64_t mixed = state;
      mixed = (mixed ^ (mixed >> 30U)) * 0xBF58476D1CE4E5B9U;
      mixed = (mixed ^ (mixed >> 27U)) * 0x94D049BB133111EBU;
      return mixed ^ (mixed >> 31U);
    }

    // From 0 to limit - 1; limit must be positive.
    int Below(int limit) {
      const std::uint64_t high = Next() >> 32U;
      return static_cast<int>((high * static_cast<std::uint64_t>(limit)) >>
                              32U);
    }

    // From 0 to 0.9999, in steps of 0.0001, as the original's are.
    // Original: 0x41de00.
    double Fraction() {
      constexpr int STEPS = 10'000;
      constexpr double STEP = 0.0001;
      return Below(STEPS) * STEP;
    }

    void AddTo(Fingerprint& fingerprint) const {
      fingerprint.Add(state);
    }

  private:
    std::uint64_t state;
  };

}  // namespace ace::game
