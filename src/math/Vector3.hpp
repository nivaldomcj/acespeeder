#pragma once

#include <cmath>

namespace ace::math {

  struct Vector3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    bool operator==(const Vector3&) const = default;
  };

  // From parts worked out in double.
  constexpr Vector3 VectorOf(double x, double y, double z) {
    return {
        .x = static_cast<float>(x),
        .y = static_cast<float>(y),
        .z = static_cast<float>(z),
    };
  }

  constexpr Vector3 operator+(const Vector3& a, const Vector3& b) {
    return {.x = a.x + b.x, .y = a.y + b.y, .z = a.z + b.z};
  }

  constexpr Vector3 operator-(const Vector3& a, const Vector3& b) {
    return {.x = a.x - b.x, .y = a.y - b.y, .z = a.z - b.z};
  }

  constexpr Vector3 operator*(float factor, const Vector3& a) {
    return {.x = factor * a.x, .y = factor * a.y, .z = factor * a.z};
  }

  // With a factor that float can't hold exactly.
  constexpr Vector3 operator*(double factor, const Vector3& a) {
    return {
        .x = static_cast<float>(factor * a.x),
        .y = static_cast<float>(factor * a.y),
        .z = static_cast<float>(factor * a.z),
    };
  }

  // Sums of products are worked out in double and rounded once at the end,
  // and from z to x, both as the original does: then a race goes the same
  // way as in the original, down to the last bit.
  constexpr double DoubleDot(const Vector3& a, const Vector3& b) {
    return double{a.z} * b.z + double{a.y} * b.y + double{a.x} * b.x;
  }

  constexpr float Dot(const Vector3& a, const Vector3& b) {
    return static_cast<float>(DoubleDot(a, b));
  }

  constexpr Vector3 Cross(const Vector3& a, const Vector3& b) {
    return {
        .x = static_cast<float>(double{a.y} * b.z - double{a.z} * b.y),
        .y = static_cast<float>(double{a.z} * b.x - double{a.x} * b.z),
        .z = static_cast<float>(double{a.x} * b.y - double{a.y} * b.x),
    };
  }

  inline float Length(const Vector3& a) {
    return static_cast<float>(std::sqrt(DoubleDot(a, a)));
  }

  // Part of the way (0 to 1) from one to the other.
  constexpr Vector3 Mix(const Vector3& from, const Vector3& to, float part) {
    return (1.0f - part) * from + part * to;
  }

  // Part of the way (0 to 1) from one to the other on a curve that bends
  // towards a third point. Original: 0x41da40.
  constexpr Vector3 Curve(const Vector3& from, const Vector3& towards,
                          const Vector3& to, double part) {
    const double rest = 1.0 - part;
    return rest * rest * (from - towards) + part * part * (to - towards) +
           towards;
  }

  // The same direction, one unit long. The vector must have a length.
  inline Vector3 Normalized(const Vector3& a) {
    return 1.0f / Length(a) * a;
  }

}  // namespace ace::math
