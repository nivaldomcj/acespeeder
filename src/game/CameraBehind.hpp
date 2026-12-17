#pragma once

#include "game/Controls.hpp"
#include "game/Fingerprint.hpp"
#include "game/Motion.hpp"
#include "math/Pose.hpp"

namespace ace::game {

  // Stands in for the race's cameras until they are ported: it is fixed
  // behind a machine, at one of the four distances the player can pick.
  class CameraBehind {
  public:
    explicit CameraBehind(const math::Pose& machine);

    // Follows the machine, which has moved, or jumped somewhere else.
    void Advance(const math::Pose& machine, const Controls& controls,
                 bool hasJumped = false);

    // Looks on from where it is.
    void Stay();

    [[nodiscard]] const Motion& Place() const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    int view = 1;
    Motion place;
  };

}  // namespace ace::game
