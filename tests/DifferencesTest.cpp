#include "Differences.hpp"

#include <catch2/catch_test_macros.hpp>

#include <limits>

using ace::tests::Worst;

TEST_CASE("a difference that is not a number is the worst of all") {
  constexpr float BROKEN = std::numeric_limits<float>::quiet_NaN();
  CHECK(Worst({1.0f, 3.0f, 2.0f}) == 3.0f);
  CHECK(Worst({BROKEN, 1.0f}) == std::numeric_limits<float>::infinity());
  CHECK(Worst({1.0f, BROKEN}) == std::numeric_limits<float>::infinity());
}
