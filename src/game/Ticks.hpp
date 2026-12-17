#pragma once

#include <chrono>

namespace ace::game {

  // The game goes on in ticks of this length, as the original does.
  // Original: 0x420370.
  constexpr std::chrono::milliseconds TICK_LENGTH{33};

  constexpr float TICKS_PER_SECOND =
      1000.0f / static_cast<float>(TICK_LENGTH.count());

  // A slow frame runs at most this many, and the rest is dropped: the game
  // slows down instead of jumping ahead. Original: 0x420390.
  constexpr int MAX_TICKS_PER_FRAME = 5;

  // The original's screens have a clock of their own, which what flickers
  // and changes on them follows. It goes on by this much each tick.
  constexpr float SCREEN_TIME_PER_TICK = 1.65f;

  // How long a screen takes to close when the player leaves it.
  constexpr int CLOSING_TICKS = 61;

  // How long a screen has been running, in ticks, in a picture drawn part of
  // the way (0 to 1) from the last tick but one to the last.
  constexpr float TicksAt(int ticks, float part) {
    return ticks == 0 ? 0.0f : static_cast<float>(ticks - 1) + part;
  }

}  // namespace ace::game
