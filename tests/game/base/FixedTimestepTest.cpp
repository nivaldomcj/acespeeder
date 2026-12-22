#include "game/base/FixedTimestep.hpp"
#include "game/base/Ticks.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>

using ace::game::FixedTimestep;
using std::chrono::milliseconds;

TEST_CASE("whole ticks run; the rest waits for the next frame") {
  FixedTimestep timestep(milliseconds{10}, 5);
  CHECK(timestep.Advance(milliseconds{25}) == 2);
  CHECK(timestep.Advance(milliseconds{4}) == 0);
  CHECK(timestep.Advance(milliseconds{1}) == 1);
}

TEST_CASE("a long stall runs at most the cap and drops the backlog") {
  FixedTimestep timestep(milliseconds{10}, 5);
  CHECK(timestep.Advance(milliseconds{1005}) == 5);
  // Only the 5 ms that did not make a whole tick are left.
  CHECK(timestep.Advance(milliseconds{4}) == 0);
  CHECK(timestep.Advance(milliseconds{1}) == 1);
}

TEST_CASE("a clock running backwards adds nothing") {
  FixedTimestep timestep(milliseconds{10}, 5);
  CHECK(timestep.Advance(milliseconds{-50}) == 0);
  CHECK(timestep.Advance(milliseconds{10}) == 1);
}

TEST_CASE("the fraction tells how far the next tick has come") {
  FixedTimestep timestep(milliseconds{10}, 5);
  CHECK(timestep.Fraction() == 0.0f);
  timestep.Advance(milliseconds{25});
  CHECK(timestep.Fraction() == 0.5f);
  timestep.Advance(milliseconds{5});
  CHECK(timestep.Fraction() == 0.0f);
  timestep.Advance(milliseconds{1003});
  CHECK(timestep.Fraction() == 0.3f);
  timestep.Reset();
  CHECK(timestep.Fraction() == 0.0f);
}

TEST_CASE("the original's ticks add up the same at every frame rate") {
  for (const int framesPerSecond : {30, 60, 120, 144}) {
    CAPTURE(framesPerSecond);
    FixedTimestep timestep(ace::game::TICK_LENGTH,
                           ace::game::MAX_TICKS_PER_FRAME);
    int ticks = 0;
    for (int frame = 0; frame < framesPerSecond * 60; ++frame) {
      ticks += timestep.Advance(std::chrono::nanoseconds{1'000'000'000} /
                                framesPerSecond);
    }
    // A minute holds 1,818 whole ticks of 33 ms.
    CHECK(ticks == 1818);
  }
}

TEST_CASE("reset forgets the partial tick") {
  FixedTimestep timestep(milliseconds{10}, 5);
  CHECK(timestep.Advance(milliseconds{9}) == 0);
  timestep.Reset();
  CHECK(timestep.Advance(milliseconds{9}) == 0);
  CHECK(timestep.Advance(milliseconds{1}) == 1);
}
