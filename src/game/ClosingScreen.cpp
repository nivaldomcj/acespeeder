#include "game/ClosingScreen.hpp"

#include <algorithm>

namespace ace::game {

  bool ClosingScreen::Advance() {
    const bool isOver = ticks >= LENGTH;
    ++ticks;
    return isOver;
  }

  int ClosingScreen::TicksLeft() const {
    return std::max(LENGTH - ticks, 0);
  }

  void ClosingScreen::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(ticks);
  }

}  // namespace ace::game
