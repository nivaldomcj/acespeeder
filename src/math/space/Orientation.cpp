#include "math/space/Orientation.hpp"

#include "math/numbers/Trigonometry.hpp"

namespace ace::math {

  Vector3 ToWorld(const Vector3& vector, const Orientation& orientation) {
    const auto& [right, up, forward] = orientation;
    return {
        .x = Dot(vector, {.x = right.x, .y = up.x, .z = forward.x}),
        .y = Dot(vector, {.x = right.y, .y = up.y, .z = forward.y}),
        .z = Dot(vector, {.x = right.z, .y = up.z, .z = forward.z}),
    };
  }

  Vector3 ToLocal(const Vector3& vector, const Orientation& orientation) {
    return {
        .x = Dot(vector, orientation.right),
        .y = Dot(vector, orientation.up),
        .z = Dot(vector, orientation.forward),
    };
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
    return Facing(from, to, {.y = 1.0f});
  }

  Orientation Facing(const Vector3& from, const Vector3& to,
                     const Vector3& up) {
    const Vector3 forward = Normalized(to - from);
    const Vector3 right = Normalized(Cross(up, forward));
    return {
        .right = right,
        .up = Normalized(Cross(forward, right)),
        .forward = forward,
    };
  }

}  // namespace ace::math
