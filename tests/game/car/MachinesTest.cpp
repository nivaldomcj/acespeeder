#include "game/car/Machines.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>

TEST_CASE("the machines steer in the order of the menu's numbers") {
  // The numbers are 70, 90, 60, 30, 100, 80, 50 and 40.
  constexpr std::array PERCENTS{104, 118, 96, 75, 125, 111, 89, 82};
  int machine = 0;
  for (const int percent : PERCENTS) {
    CAPTURE(machine);
    CHECK(ace::game::SteeringPercentOf(machine) == percent);
    ++machine;
  }
}
