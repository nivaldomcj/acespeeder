#pragma once

#include "game/Fingerprint.hpp"

namespace ace::game {

  // The sequence that follows a completed stage. For now only its length;
  // what it shows comes with the screens' own logic. Original: 0x40f590.
  class ClosingScreen {
  public:
    // Returns true in the tick it is over.
    bool Advance();

    [[nodiscard]] int TicksLeft() const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    // 2,700 on the screen's own clock.
    static constexpr int LENGTH = 1637;

    int ticks = 0;
  };

}  // namespace ace::game
