#pragma once

#include "math/space/Orientation.hpp"

namespace ace::viewer {

  // Which way a camera points, in degrees: first it leans to its side, then
  // it looks down or up, then it turns around.
  struct CameraAngles {
    // To the right of the world's z axis, from -180 to 180.
    float heading = 0.0f;
    // Down, from -90 to 90.
    float tilt = 0.0f;
    // From -180 to 180.
    float bank = 0.0f;
  };

  constexpr float STEEPEST_TILT = 90.0f;
  constexpr float HALF_TURN = 180.0f;

  math::Orientation OrientationOf(const CameraAngles& angles);

  // The way back. Straight up or down there is no telling a turn from a lean:
  // then it is all heading.
  CameraAngles AnglesOf(const math::Orientation& orientation);

}  // namespace ace::viewer
