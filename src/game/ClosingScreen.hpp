#pragma once

#include "game/Fingerprint.hpp"
#include "game/SaveData.hpp"

namespace ace::game {

  // The sequence that follows a completed stage. For now only its length
  // and the stage's rank, which it shows; the rest comes with the screens'
  // own logic. Original: 0x40f590.
  class ClosingScreen {
  public:
    explicit ClosingScreen(Rank rank = Rank::NONE) : rank(rank) {}

    // Returns true in the tick it is over.
    bool Advance();

    [[nodiscard]] int TicksLeft() const;
    // Original: 0x454740, read by 0x40f820.
    [[nodiscard]] Rank StageRank() const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    // 2,700 on the screen's own clock.
    static constexpr int LENGTH = 1637;

    Rank rank;
    int ticks = 0;
  };

}  // namespace ace::game
