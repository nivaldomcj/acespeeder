#include "game/base/Random.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>

using ace::game::Random;

TEST_CASE("the random numbers are SplitMix64's") {
  // Published with the algorithm for this seed.
  Random random(1234567);
  CHECK(random.Next() == 6457827717110365317U);
  CHECK(random.Next() == 3203168211198807973U);
  CHECK(random.Next() == 9817491932198370423U);
}

TEST_CASE("random numbers below a limit are all about as frequent") {
  Random random(1);
  std::array<int, 3> counts{};
  for (int i = 0; i < 30'000; ++i) {
    ++counts.at(static_cast<std::size_t>(random.Below(3)));
  }
  for (const int count : counts) {
    CHECK(count > 9'700);
    CHECK(count < 10'300);
  }
}
