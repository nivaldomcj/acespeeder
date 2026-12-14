#include "game/FixedTimestep.hpp"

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

TEST_CASE("reset forgets the partial tick") {
  FixedTimestep timestep(milliseconds{10}, 5);
  CHECK(timestep.Advance(milliseconds{9}) == 0);
  timestep.Reset();
  CHECK(timestep.Advance(milliseconds{9}) == 0);
  CHECK(timestep.Advance(milliseconds{1}) == 1);
}
