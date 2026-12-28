#include "math/space/Orientation.hpp"
#include "viewer/views/CameraAngles.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using ace::math::Orientation;
using ace::math::Vector3;
using ace::viewer::AnglesOf;
using ace::viewer::CameraAngles;
using ace::viewer::OrientationOf;
using Catch::Matchers::WithinAbs;

namespace {

  void CheckClose(const Vector3& one, const Vector3& other) {
    CHECK_THAT(Length(one - other), WithinAbs(0.0, 2.0e-3));
  }

  void CheckClose(const Orientation& one, const Orientation& other) {
    CheckClose(one.right, other.right);
    CheckClose(one.up, other.up);
    CheckClose(one.forward, other.forward);
  }

}  // namespace

TEST_CASE("a camera's angles say which way it points") {
  CheckClose(OrientationOf({}), Orientation{});
  // To the right, along the world's x axis.
  CheckClose(OrientationOf({.heading = 90.0f}).forward, {.x = 1.0f});
  // Down.
  CheckClose(OrientationOf({.tilt = 90.0f}).forward, {.y = -1.0f});
  // A lean doesn't change where it looks.
  CheckClose(OrientationOf({.heading = 90.0f, .bank = 45.0f}).forward,
             {.x = 1.0f});
}

TEST_CASE("a camera turned into angles and back points the same way") {
  const float heading = GENERATE(-180.0f, -95.0f, 0.0f, 10.0f, 179.0f);
  const float tilt = GENERATE(-90.0f, -89.0f, -30.0f, 0.0f, 60.0f, 90.0f);
  const float bank = GENERATE(-170.0f, -45.0f, 0.0f, 90.0f, 180.0f);
  CAPTURE(heading, tilt, bank);
  const Orientation orientation =
      OrientationOf({.heading = heading, .tilt = tilt, .bank = bank});
  const CameraAngles angles = AnglesOf(orientation);
  CheckClose(OrientationOf(angles), orientation);
  CHECK_THAT(angles.tilt, WithinAbs(tilt, 0.1));
}

TEST_CASE("a camera's angles come back as they were") {
  const CameraAngles angles = AnglesOf(
      OrientationOf({.heading = -120.0f, .tilt = 25.0f, .bank = 70.0f}));
  CHECK_THAT(angles.heading, WithinAbs(-120.0, 0.01));
  CHECK_THAT(angles.tilt, WithinAbs(25.0, 0.01));
  CHECK_THAT(angles.bank, WithinAbs(70.0, 0.01));
}
