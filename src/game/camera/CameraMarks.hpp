#pragma once

#include "math/space/Vector3.hpp"

#include <span>

namespace ace::game {

  // A place and what the camera looks at there, at a time on some clock.
  struct CameraMark {
    double time = 0.0;
    math::Vector3 place;
    math::Vector3 target;
  };

  // Where a camera is at this time that goes straight from each mark to the
  // next and stays at the last one. The time is not before the first one's.
  CameraMark AlongMarks(std::span<const CameraMark> marks, double time);

}  // namespace ace::game
