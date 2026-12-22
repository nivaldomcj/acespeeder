#include "game/screens/Doors.hpp"
#include "game/screens/Easing.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using ace::game::Bounce;
using ace::game::Doors;
using ace::game::SlideOpen;
using ace::game::SwingIn;
using ace::math::Pose;
using Catch::Approx;

TEST_CASE("something swings in, a little too low and back") {
  CHECK(SwingIn(0.0) == Approx(3.14));
  CHECK(SwingIn(0.5) > 0.0);
  CHECK(SwingIn(1.3) < 0.0);
  CHECK(SwingIn(1.74) == Approx(0.0).margin(0.01));
  CHECK(SwingIn(5.0) == 0.0);
}

TEST_CASE("something falls and bounces, ever less") {
  CHECK(Bounce(0.0) == 1.0);
  CHECK(Bounce(0.5) == Approx(0.0).margin(1e-9));
  // Each bounce is as high as it is long.
  CHECK(Bounce(0.54) == Approx(0.08));
  CHECK(Bounce(0.58 + 0.028) == Approx(0.056));
  CHECK(Bounce(10.0) == 0.0);
  for (int hundredths = 0; hundredths < 100; ++hundredths) {
    CHECK(Bounce(hundredths * 0.01) >= 0.0);
  }
}

TEST_CASE("doors slide open once") {
  CHECK(SlideOpen(0.0) == Approx(0.0).margin(1e-5));
  CHECK(SlideOpen(0.785) == Approx(0.5).margin(0.001));
  CHECK(SlideOpen(1.58) == 1.0);
  double last = 0.0;
  for (int hundredths = 1; hundredths < 160; ++hundredths) {
    const double open = SlideOpen(hundredths * 0.01);
    CHECK(open > last - 1e-9);
    last = open;
  }
}

TEST_CASE("the doors stand in front of the camera and open away from it") {
  Doors doors;
  // A new screen is drawn before its first tick, behind shut doors.
  REQUIRE(doors.AreShown());
  const auto shut = doors.At(1.0f, {});
  doors.Advance();
  doors.Open(0.0);
  REQUIRE(doors.AreShown());
  CHECK(doors.At(1.0f, {}).front().position.y ==
        Approx(shut.front().position.y).margin(0.001));
  // They overlap a little.
  CHECK(shut.front().position.y == Approx(-0.5f).margin(0.001));
  CHECK(shut.back().position.y == Approx(0.5f).margin(0.001));
  CHECK(shut.front().position.z == 50.0f);
  CHECK(shut.front().orientation.forward.z == -1.0f);

  doors.Advance();
  doors.Open(50.0);
  const auto open = doors.At(1.0f, {});
  CHECK(open.front().position.y > 30.0f);
  CHECK(open.back().position.y == -open.front().position.y);
  // Between two ticks they are on the way.
  const float halfway = doors.At(0.5f, {}).front().position.y;
  CHECK(halfway ==
        Approx((shut.front().position.y + open.front().position.y) / 2.0f));

  // They go along with the camera.
  const Pose camera{.position = {.x = 7.0f, .y = 100.0f}};
  CHECK(doors.At(1.0f, camera).front().position.x == 7.0f);
  CHECK(doors.At(1.0f, camera).front().position.y ==
        Approx(open.front().position.y + 100.0f));

  // Open, they are out of sight.
  doors.Advance();
  doors.Open(110.0);
  CHECK(!doors.AreShown());
}

TEST_CASE("the doors fall shut") {
  Doors doors;
  doors.Advance();
  doors.Open(110.0);
  REQUIRE(!doors.AreShown());
  float lowest = 100.0f;
  for (int tick = 0; tick < 61; ++tick) {
    doors.Advance();
    doors.Close(tick * 1.65);
    REQUIRE(doors.AreShown());
    lowest = std::min(lowest, doors.At(1.0f, {}).front().position.y);
  }
  CHECK(lowest == Approx(-0.5f).margin(0.5));
  CHECK(doors.At(1.0f, {}).front().position.y < 3.0f);
  doors.Advance();
  CHECK(!doors.AreShown());
}
