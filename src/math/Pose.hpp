#pragma once

#include "math/Orientation.hpp"
#include "math/Vector3.hpp"

namespace ace::math {

  // Where something is and which way it points.
  struct Pose {
    Vector3 position;
    Orientation orientation;

    bool operator==(const Pose&) const = default;
  };

  // The pose part of the way from one to the other: 0 is the first, 1 the
  // second. It is for the small steps between two ticks. Turns so large
  // that there is no clear way between them give the second orientation.
  Pose Between(const Pose& from, const Pose& to, float part);

}  // namespace ace::math
