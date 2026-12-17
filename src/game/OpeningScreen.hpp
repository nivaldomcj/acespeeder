#pragma once

#include "game/Controls.hpp"
#include "game/Fingerprint.hpp"

namespace ace::game {

  // The sequence the game starts with. For now only its length; what it
  // shows comes with the screens' own logic. Original: 0x41ad50.
  class OpeningScreen {
  public:
    // Returns true in the tick it is over.
    bool Advance(const Controls& controls);

    [[nodiscard]] int TicksLeft() const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    static constexpr int LENGTH = 1360;

    int ticks = 0;
  };

}  // namespace ace::game
