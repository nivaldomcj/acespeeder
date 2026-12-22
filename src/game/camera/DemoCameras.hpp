#pragma once

#include "math/space/Pose.hpp"

// The course demo's own cameras. time is on the screen's clock, since their
// part of the demo began. Original: 0x415ef0.
namespace ace::game {

  // Comes in low over the ground from far away and up over the course.
  math::Pose DemoFlightCamera(double time);

  // Circles the start sign ever closer, twice as the sign turns once, and
  // then a little away from it again. sign is where it stands in a race.
  math::Pose DemoSignCamera(const math::Pose& sign, double time);
  math::Pose DemoTunnelCamera(const math::Pose& sign, double time);

  // The sign itself, turning.
  math::Pose TurningSign(const math::Pose& sign, double time);

  // The tunnel that rushes past it.
  math::Pose RushingTunnel(const math::Pose& sign, double time);

}  // namespace ace::game
