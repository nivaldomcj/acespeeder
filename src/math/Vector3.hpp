#pragma once

namespace ace::math {

  struct Vector3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    bool operator==(const Vector3&) const = default;
  };

  constexpr Vector3 operator+(const Vector3& a, const Vector3& b) {
    return {.x = a.x + b.x, .y = a.y + b.y, .z = a.z + b.z};
  }

  constexpr Vector3 operator-(const Vector3& a, const Vector3& b) {
    return {.x = a.x - b.x, .y = a.y - b.y, .z = a.z - b.z};
  }

  constexpr float Dot(const Vector3& a, const Vector3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
  }

  constexpr Vector3 Cross(const Vector3& a, const Vector3& b) {
    return {
        .x = a.y * b.z - a.z * b.y,
        .y = a.z * b.x - a.x * b.z,
        .z = a.x * b.y - a.y * b.x,
    };
  }

}  // namespace ace::math
