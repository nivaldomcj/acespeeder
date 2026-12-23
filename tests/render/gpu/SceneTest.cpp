#include "render/gpu/Scene.hpp"

#include <catch2/catch_test_macros.hpp>

using ace::render::Camera;
using ace::render::IsInSight;

TEST_CASE("what the camera can't see is out of its sight") {
  // Sees one unit up and down for each ahead, and twice that to the sides.
  const Camera camera{.halfHeight = 1.0f, .near = 1.0f, .far = 1000.0f};
  constexpr float ASPECT = 2.0f;
  const auto isSeen = [&](float x, float y, float z, float radius) {
    return IsInSight({.middle = {.x = x, .y = y, .z = z}, .radius = radius},
                     camera, ASPECT);
  };
  CHECK(isSeen(0.0f, 0.0f, 100.0f, 1.0f));
  // Behind, and so large that it reaches past the camera.
  CHECK_FALSE(isSeen(0.0f, 0.0f, -10.0f, 5.0f));
  CHECK(isSeen(0.0f, 0.0f, -10.0f, 12.0f));
  // Farther than it sees.
  CHECK_FALSE(isSeen(0.0f, 0.0f, 1010.0f, 5.0f));
  CHECK(isSeen(0.0f, 0.0f, 1010.0f, 15.0f));
  // At 100 ahead the picture ends at 100 up and down and 200 to the sides.
  for (const float side : {1.0f, -1.0f}) {
    CAPTURE(side);
    CHECK(isSeen(side * 199.0f, 0.0f, 100.0f, 0.1f));
    CHECK_FALSE(isSeen(side * 201.0f, 0.0f, 100.0f, 0.1f));
    CHECK(isSeen(0.0f, side * 99.0f, 100.0f, 0.1f));
    CHECK_FALSE(isSeen(0.0f, side * 101.0f, 100.0f, 0.1f));
    // Its edge still shows: the side is 7.07 away, and 14.1.
    CHECK(isSeen(0.0f, side * 110.0f, 100.0f, 7.2f));
    CHECK_FALSE(isSeen(0.0f, side * 110.0f, 100.0f, 7.0f));
  }
}

TEST_CASE("the camera's sight goes with its place and its direction") {
  const Camera camera{
      .position = {.x = 50.0f},
      .orientation = ace::math::AroundY(1.57079633f),
      .halfHeight = 1.0f,
  };
  // It looks along x.
  CHECK(IsInSight({.middle = {.x = 100.0f}, .radius = 1.0f}, camera, 1.0f));
  CHECK_FALSE(
      IsInSight({.middle = {.x = 10.0f}, .radius = 1.0f}, camera, 1.0f));
  CHECK_FALSE(IsInSight({.middle = {.x = 50.0f, .z = 100.0f}, .radius = 1.0f},
                        camera, 1.0f));
}
