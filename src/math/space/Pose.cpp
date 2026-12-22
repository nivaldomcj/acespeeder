#include "math/space/Pose.hpp"

namespace ace::math {

  namespace {

    Orientation Between(const Orientation& from, const Orientation& to,
                        float part) {
      const auto mix = [part](const Vector3& a, const Vector3& b) {
        return a + part * (b - a);
      };
      // Mixed directions are no longer at right angles or one unit long.
      // Far apart, they get so short that they no longer point anywhere.
      constexpr float SHORTEST = 0.1f;
      const Vector3 forward = mix(from.forward, to.forward);
      const Vector3 right = Cross(mix(from.up, to.up), forward);
      if (Length(forward) < SHORTEST || Length(right) < SHORTEST) {
        return to;
      }
      const Orientation mixed{
          .right = Normalized(right),
          .forward = Normalized(forward),
      };
      return {
          .right = mixed.right,
          .up = Cross(mixed.forward, mixed.right),
          .forward = mixed.forward,
      };
    }

  }  // namespace

  Pose ToWorld(const Pose& own, const Pose& base) {
    return {
        .position = base.position + ToWorld(own.position, base.orientation),
        .orientation = own.orientation * base.orientation,
    };
  }

  Pose LookingFrom(const Vector3& place, const Vector3& target,
                   const Pose& base) {
    return ToWorld(
        Pose{.position = place, .orientation = Facing(place, target)}, base);
  }

  Pose Between(const Pose& from, const Pose& to, float part) {
    // Exactly, so that what stands still does not tremble.
    if (part <= 0.0f || from == to) {
      return from;
    }
    if (part >= 1.0f) {
      return to;
    }
    return {
        .position = from.position + part * (to.position - from.position),
        .orientation = Between(from.orientation, to.orientation, part),
    };
  }

}  // namespace ace::math
