#include "game/base/Motion.hpp"

#include <catch2/catch_test_macros.hpp>

using ace::game::Motion;
using ace::math::Pose;

TEST_CASE("what moves is drawn between its last two places") {
  Motion motion(Pose{.position = {.x = 10.0f}});
  CHECK(motion.At(0.5f).position.x == 10.0f);
  motion.MoveTo({.position = {.x = 20.0f}});
  CHECK(motion.Now().position.x == 20.0f);
  CHECK(motion.At(0.0f).position.x == 10.0f);
  CHECK(motion.At(0.25f).position.x == 12.5f);
  CHECK(motion.At(1.0f).position.x == 20.0f);
  // It stops.
  motion.MoveTo({.position = {.x = 20.0f}});
  CHECK(motion.At(0.5f).position.x == 20.0f);
}

TEST_CASE("what jumps is never drawn on the way") {
  Motion motion(Pose{.position = {.x = 10.0f}});
  motion.JumpTo({.position = {.x = 500.0f}});
  CHECK(motion.At(0.0f).position.x == 500.0f);
  CHECK(motion.At(0.5f).position.x == 500.0f);
}
