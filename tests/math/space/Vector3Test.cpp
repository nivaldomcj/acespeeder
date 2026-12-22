#include "math/space/Vector3.hpp"

#include <catch2/catch_test_macros.hpp>

using ace::math::Vector3;

TEST_CASE("vectors add, subtract and multiply") {
  const Vector3 a{.x = 1.0f, .y = 2.0f, .z = 3.0f};
  const Vector3 b{.x = 10.0f, .y = 30.0f, .z = 50.0f};
  CHECK(a + b == Vector3{.x = 11.0f, .y = 32.0f, .z = 53.0f});
  CHECK(b - a == Vector3{.x = 9.0f, .y = 28.0f, .z = 47.0f});
  CHECK(Dot(a, b) == 220.0f);

  CHECK(Cross(a, b) == Vector3{.x = 10.0f, .y = -20.0f, .z = 10.0f});
  const Vector3 x{.x = 1.0f};
  const Vector3 y{.y = 1.0f};
  const Vector3 z{.z = 1.0f};
  CHECK(Cross(x, y) == z);
  CHECK(Cross(y, z) == x);
  CHECK(Cross(z, x) == y);
}
