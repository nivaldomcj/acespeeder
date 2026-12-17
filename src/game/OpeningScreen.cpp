#include "game/OpeningScreen.hpp"

#include <algorithm>

namespace ace::game {

  bool OpeningScreen::Advance(const Controls& controls) {
    constexpr int FIRST_SKIP = 60;
    // Skipping goes to the last part, not past it.
    constexpr int LAST_PART = 1150;
    if (controls.IsHeld(Control::BUTTON) && ticks > FIRST_SKIP &&
        ticks < LAST_PART) {
      ticks = LAST_PART;
    }
    const bool isOver = ticks > LENGTH;
    ++ticks;
    return isOver;
  }

  int OpeningScreen::TicksLeft() const {
    return std::max(LENGTH - ticks, 0);
  }

  void OpeningScreen::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(ticks);
  }

}  // namespace ace::game
