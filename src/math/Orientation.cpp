#include "math/Orientation.hpp"

#include "math/Trigonometry.hpp"

namespace ace::math {

  Vector3 ToWorld(const Vector3& vector, const Orientation& orientation) {
    return vector.x * orientation.right + vector.y * orientation.up +
           vector.z * orientation.forward;
  }

  Orientation operator*(const Orientation& inner, const Orientation& outer) {
    return {
        .right = ToWorld(inner.right, outer),
        .up = ToWorld(inner.up, outer),
        .forward = ToWorld(inner.forward, outer),
    };
  }

  Orientation AroundX(float angle) {
    const auto sine = static_cast<float>(Sin(angle));
    const auto cosine = static_cast<float>(Cos(angle));
    return {
        .up = {.y = cosine, .z = sine},
        .forward = {.y = -sine, .z = cosine},
    };
  }

  Orientation AroundY(float angle) {
    const auto sine = static_cast<float>(Sin(angle));
    const auto cosine = static_cast<float>(Cos(angle));
    return {
        .right = {.x = cosine, .z = -sine},
        .forward = {.x = sine, .z = cosine},
    };
  }

  Orientation AroundZ(float angle) {
    const auto sine = static_cast<float>(Sin(angle));
    const auto cosine = static_cast<float>(Cos(angle));
    return {
        .right = {.x = cosine, .y = -sine},
        .up = {.x = sine, .y = cosine},
    };
  }

  Orientation Facing(const Vector3& from, const Vector3& to) {
    const Vector3 forward = Normalized(to - from);
    const Vector3 right = Normalized(Vector3{.x = forward.z, .z = -forward.x});
    return {
        .right = right,
        .up = Normalized(Cross(forward, right)),
        .forward = forward,
    };
  }

}  // namespace ace::math
