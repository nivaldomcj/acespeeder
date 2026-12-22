#pragma once

#include "math/space/Orientation.hpp"
#include "math/space/Vector3.hpp"

namespace ace::math {

  // Where something is and which way it points.
  struct Pose {
    Vector3 position;
    Orientation orientation;

    bool operator==(const Pose&) const = default;
  };

  // A pose that is given in the directions of another and seen from it, in
  // the world.
  Pose ToWorld(const Pose& own, const Pose& base);

  // Something that stands at place and looks at target, both in the
  // directions of base and seen from it.
  Pose LookingFrom(const Vector3& place, const Vector3& target,
                   const Pose& base);

  // The pose part of the way from one to the other: 0 is the first, 1 the
  // second. It is for the small steps between two ticks. Turns so large
  // that there is no clear way between them give the second orientation.
  Pose Between(const Pose& from, const Pose& to, float part);

}  // namespace ace::math
