#include "math/space/Orientation.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>

using ace::math::AroundX;
using ace::math::AroundY;
using ace::math::AroundZ;
using ace::math::Facing;
using ace::math::Orientation;
using ace::math::Vector3;

namespace {

  constexpr float QUARTER = 1.57079633f;
  constexpr Vector3 X{.x = 1.0f};
  constexpr Vector3 Y{.y = 1.0f};
  constexpr Vector3 Z{.z = 1.0f};

  bool Near(const Vector3& a, const Vector3& b) {
    return Length(a - b) < 1.0e-6f;
  }

  bool Near(const Orientation& a, const Orientation& b) {
    return Near(a.right, b.right) && Near(a.up, b.up) &&
           Near(a.forward, b.forward);
  }

}  // namespace

TEST_CASE("a quarter turn moves one axis onto the next") {
  CHECK(Near(AroundX(QUARTER), {X, Z, -1.0f * Y}));
  CHECK(Near(AroundY(QUARTER), {-1.0f * Z, Y, X}));
  CHECK(Near(AroundZ(QUARTER), {-1.0f * Y, X, Z}));
}

TEST_CASE("orientations combine from the inside out") {
  const Orientation left = AroundY(-QUARTER);
  // A thing that faces left and then leans about its own forward axis.
  const Orientation leaning = AroundZ(QUARTER) * left;
  CHECK(Near(leaning.forward, left.forward));
  CHECK(Near(leaning.up, left.right));
  CHECK(Near(ToWorld(Y, leaning), leaning.up));
  CHECK(Near(Orientation{} * left, left));
  CHECK(Near(left * Orientation{}, left));
  CHECK(Near(ToWorld({.x = 1.0f, .y = 2.0f, .z = 3.0f}, left),
             {.x = -3.0f, .y = 2.0f, .z = 1.0f}));
}

TEST_CASE("facing a point keeps its top up") {
  const Vector3 from{.x = 1.0f, .y = 2.0f, .z = 3.0f};
  const Orientation facing = Facing(from, {.x = 4.0f, .y = 2.0f, .z = 7.0f});
  CHECK(Near(facing.forward, {.x = 0.6f, .z = 0.8f}));
  CHECK(Near(facing.right, {.x = 0.8f, .z = -0.6f}));
  CHECK(Near(facing.up, Y));
  const Orientation down = Facing(from, {.x = 1.0f, .y = -2.0f, .z = 6.0f});
  CHECK(Near(down.forward, {.y = -0.8f, .z = 0.6f}));
  CHECK(Near(down.right, X));
  CHECK(Near(down.up, {.y = 0.6f, .z = 0.8f}));
}
