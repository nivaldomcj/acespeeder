#include "game/race/Rush.hpp"

#include <catch2/catch_test_macros.hpp>

using ace::game::Rush;

namespace {

  // The fastest machine's speed without a push, and any machine's on a pad.
  constexpr float USUAL = 48.0f;
  constexpr float PUSHED = 70.0f;

  void Follow(Rush& rush, float speed, int ticks) {
    for (int i = 0; i < ticks; ++i) {
      rush.Follow(speed);
    }
  }

}  // namespace

TEST_CASE("there is a rush only above the usual speed") {
  Rush rush;
  CHECK(rush.At(1.0f) == 0.0f);
  Follow(rush, USUAL, 100);
  CHECK(rush.At(1.0f) == 0.0f);
  Follow(rush, PUSHED, 5);
  CHECK(rush.At(1.0f) > 0.9f);
  CHECK(rush.At(1.0f) <= 1.0f);
}

TEST_CASE("a rush goes more slowly than it comes, and wholly") {
  Rush rush;
  Follow(rush, PUSHED, 10);
  Follow(rush, USUAL, 5);
  CHECK(rush.At(1.0f) > 0.6f);
  // About a second after the push it is half gone, and nothing stays.
  Follow(rush, USUAL, 25);
  CHECK(rush.At(1.0f) < 0.5f);
  Follow(rush, USUAL, 120);
  CHECK(rush.At(1.0f) == 0.0f);
}

TEST_CASE("a rush has no steps between two pictures") {
  Rush rush;
  float last = 0.0f;
  for (int tick = 0; tick < 60; ++tick) {
    rush.Follow(tick < 10 ? PUSHED : USUAL);
    // A tick begins where the one before ended.
    CHECK(rush.At(0.0f) == last);
    const float half = rush.At(0.5f);
    last = rush.At(1.0f);
    CHECK((rush.At(0.0f) <= half) == (half <= last));
  }
}

TEST_CASE("a rush waits while nothing moves") {
  Rush rush;
  Follow(rush, PUSHED, 3);
  const float before = rush.At(1.0f);
  for (int i = 0; i < 50; ++i) {
    rush.Stay();
  }
  CHECK(rush.At(0.0f) == before);
  CHECK(rush.At(1.0f) == before);
}
