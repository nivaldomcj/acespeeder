#pragma once

#include "game/race/Sounds.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace ace::game {

  // How strongly a gamepad's two motors run, each from 0 to 1: the strong
  // one in the left hand and the light one in the right.
  struct Motors {
    float strong = 0.0f;
    float light = 0.0f;

    bool operator==(const Motors&) const = default;
  };

  // What a race feels like in the hand: what happens to the player's
  // machine, as its sounds tell it. The original has none of this.
  class Vibration {
  public:
    // Takes up one tick; what came before it dies down.
    void Follow(const TickSounds& sounds);
    void Stop();

    [[nodiscard]] Motors Now() const;

  private:
    // One knock: it starts as strong as this and is gone after so many
    // ticks.
    struct Knock {
      Motors motors;
      int length = 1;
      int left = 0;
    };

    // A new one of a kind takes the place of the one before.
    enum class Kind : std::uint8_t { CRASH, LANDING, ZONE, EXPLOSION, COUNT };

    void Start(Kind kind, const Motors& motors, int length);

    std::array<Knock, static_cast<std::size_t>(Kind::COUNT)> knocks;
  };

}  // namespace ace::game
