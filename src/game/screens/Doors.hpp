#pragma once

#include "game/base/Fingerprint.hpp"
#include "math/space/Pose.hpp"

#include <array>

namespace ace::game {

  // The doors between two screens: an upper and a lower half that stand just
  // in front of the camera. They open on a screen as it starts and close
  // over it as it ends. A new screen's are shut: it is already drawn before
  // its first tick, and the last screen's doors have just fallen shut.
  class Doors {
  public:
    // Starts the next tick, out of sight.
    void Advance();

    // They stay where they are in this tick, in sight or not.
    void Stay();

    // Opening or closing, so long on the screen's clock since they began to.
    // Once open they are out of sight. Original: 0x40df00 and 0x40dfd0.
    void Open(double time);
    void Close(double time);
    // Evenly on from wherever they are, until they are shut.
    void Shut();

    [[nodiscard]] bool AreShown() const;

    // The upper half and the lower one in front of this camera, part of the
    // way (0 to 1) from the last tick but one to the last.
    [[nodiscard]] std::array<math::Pose, 2> At(float part,
                                               const math::Pose& camera) const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    // Shut, the halves overlap a little.
    static constexpr float SHUT = -0.5f;

    void MoveTo(double height);

    bool areShown = true;
    // How high the upper half is above the middle of the picture, after the
    // last tick and the one before. The lower half is as far below it.
    float now = SHUT;
    float before = SHUT;
  };

}  // namespace ace::game
