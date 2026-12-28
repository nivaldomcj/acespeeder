#include "viewer/views/CameraAngles.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ace::viewer {

  namespace {

    constexpr float RADIANS = std::numbers::pi_v<float> / HALF_TURN;

  }  // namespace

  math::Orientation OrientationOf(const CameraAngles& angles) {
    return math::AroundZ(angles.bank * RADIANS) *
           math::AroundX(angles.tilt * RADIANS) *
           math::AroundY(angles.heading * RADIANS);
  }

  CameraAngles AnglesOf(const math::Orientation& orientation) {
    const math::Vector3& forward = orientation.forward;
    // How much of its front lies flat. Too little says nothing about where it
    // points.
    constexpr float LEAST = 1.0e-4f;
    CameraAngles angles{
        .tilt =
            std::atan2(-forward.y, std::hypot(forward.x, forward.z)) / RADIANS,
    };
    if (std::hypot(forward.x, forward.z) < LEAST) {
      angles.heading =
          std::atan2(-orientation.right.z, orientation.right.x) / RADIANS;
      return angles;
    }
    angles.heading = std::atan2(forward.x, forward.z) / RADIANS;
    // What is left after the other two is its lean.
    const math::Vector3 right = ToLocal(
        orientation.right,
        OrientationOf({.heading = angles.heading, .tilt = angles.tilt}));
    angles.bank = std::atan2(-right.y, right.x) / RADIANS;
    return angles;
  }

}  // namespace ace::viewer
