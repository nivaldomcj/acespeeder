#include "math/space/Pose.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <numbers>

using ace::math::AroundX;
using ace::math::AroundY;
using ace::math::Between;
using ace::math::Dot;
using ace::math::Orientation;
using ace::math::Pose;
using ace::math::Vector3;
using Catch::Matchers::WithinAbs;

namespace {

  bool Near(const Vector3& a, const Vector3& b) {
    return Length(a - b) < 1.0e-5f;
  }

  bool Near(const Orientation& a, const Orientation& b) {
    return Near(a.right, b.right) && Near(a.up, b.up) &&
           Near(a.forward, b.forward);
  }

}  // namespace

TEST_CASE("halfway between two poses is halfway along and half turned") {
  const Pose from{.position = {.x = 1.0f}, .orientation = AroundY(0.2f)};
  const Pose to{
      .position = {.x = 3.0f, .y = 4.0f},
      .orientation = AroundY(0.6f),
  };
  const Pose half = Between(from, to, 0.5f);
  CHECK(half.position == Vector3{.x = 2.0f, .y = 2.0f});
  CHECK(Near(half.orientation, AroundY(0.4f)));
}

TEST_CASE("the ends of the way are exact") {
  const Pose from{.orientation = AroundX(0.1f)};
  const Pose to{.position = {.z = 1.0f}, .orientation = AroundY(0.3f)};
  CHECK(Between(from, to, 0.0f) == from);
  CHECK(Between(from, to, 1.0f) == to);
  // What stands still doesn't tremble either.
  CHECK(Between(to, to, 0.3f) == to);
}

TEST_CASE("between two poses the axes stay at right angles") {
  const Pose from{.orientation = AroundX(0.5f)};
  const Pose to{.orientation = AroundY(1.0f) * AroundX(-0.5f)};
  const Orientation mixed = Between(from, to, 0.3f).orientation;
  CHECK_THAT(Length(mixed.right), WithinAbs(1.0, 1.0e-6));
  CHECK_THAT(Length(mixed.up), WithinAbs(1.0, 1.0e-6));
  CHECK_THAT(Length(mixed.forward), WithinAbs(1.0, 1.0e-6));
  CHECK_THAT(Dot(mixed.right, mixed.up), WithinAbs(0.0, 1.0e-6));
  CHECK_THAT(Dot(mixed.up, mixed.forward), WithinAbs(0.0, 1.0e-6));
  CHECK_THAT(Dot(mixed.forward, mixed.right), WithinAbs(0.0, 1.0e-6));
  // Not a mirror image: right x up is forward.
  CHECK(Near(Cross(mixed.right, mixed.up), mixed.forward));
}

TEST_CASE("half a turn at once has no way between") {
  const Pose from;
  const Pose to{
      .position = {.x = 2.0f},
      .orientation = AroundY(std::numbers::pi_v<float>),
  };
  const Pose half = Between(from, to, 0.5f);
  CHECK(half.position.x == 1.0f);
  CHECK(half.orientation == to.orientation);
}
