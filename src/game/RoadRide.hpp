#pragma once

#include "game/CameraBehind.hpp"
#include "game/CarPicture.hpp"
#include "game/Controls.hpp"
#include "game/Course.hpp"
#include "game/Fingerprint.hpp"
#include "game/Motion.hpp"

namespace ace::game {

  // Stands in for a car that drives itself, until those are ported: a
  // machine that follows the middle of the road at a steady speed, and a
  // camera behind it.
  class RoadRide {
  public:
    // Starts where the player's car does.
    explicit RoadRide(const Course& course);

    void Advance(const Course& course, const Controls& controls);

    [[nodiscard]] const Motion& Machine() const;
    [[nodiscard]] const Motion& Camera() const;
    [[nodiscard]] CarPicture At(float part) const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    // Segment + how far along it.
    float along;
    Motion machine;
    Motion shadow;
    CameraBehind camera;
  };

}  // namespace ace::game
