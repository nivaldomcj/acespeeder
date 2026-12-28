#pragma once

#include "game/base/Controls.hpp"
#include "game/base/Fingerprint.hpp"
#include "game/base/Motion.hpp"
#include "game/screens/Doors.hpp"
#include "game/screens/Props.hpp"
#include "math/space/Vector3.hpp"

namespace ace::game {

  // The sequence the game starts with, unless the player skips the intro, and
  // which follows the credits: the camera flies around the maker's
  // initials, which fly over an endless ground, until they stand still under
  // the word Production. Original: 0x41ad50.
  class OpeningScreen {
  public:
    // Returns true in the tick it is over.
    bool Advance(const Controls& controls);

    [[nodiscard]] int TicksLeft() const;

    [[nodiscard]] const Motion& Camera() const;
    [[nodiscard]] const Props& Models() const;
    [[nodiscard]] const Doors& DoorsAhead() const;
    // The way the light shines after the last tick, one unit long.
    [[nodiscard]] math::Vector3 Light() const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    // Its clock goes on by 1 each tick, not by 1.65 as the other screens',
    // and starts before 0: the doors stay shut until then.
    static constexpr int FIRST = -20;
    static constexpr int LAST = 1360;

    int time = FIRST;
    Motion camera;
    Props props;
    Doors doors;
  };

}  // namespace ace::game
