#include "game/car/Machines.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>

using ace::game::MachineStrength;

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

TEST_CASE("the machines are close to each other, each with its own strength") {
  constexpr std::array<MachineStrength, ace::game::MACHINES> STRENGTHS{
      {
          {.topThrust = 2.88f, .boost = 8.0f, .jump = 4.0f},
          {.topThrust = 2.85f, .boost = 7.0f, .jump = 3.5f},
          {.topThrust = 2.82f, .boost = 10.0f, .jump = 5.0f},
          {.topThrust = 2.95f, .boost = 7.0f, .jump = 3.5f},
          {.topThrust = 2.80f, .boost = 10.0f, .jump = 5.0f},
          {.topThrust = 2.90f, .boost = 7.0f, .jump = 3.5f},
          {.topThrust = 2.86f, .boost = 9.0f, .jump = 4.5f},
          {.topThrust = 2.88f, .boost = 9.0f, .jump = 4.5f},
      },
  };
  int machine = 0;
  for (const MachineStrength& strength : STRENGTHS) {
    CAPTURE(machine);
    CHECK(ace::game::StrengthOf(machine) == strength);
    ++machine;
  }
}

TEST_CASE("the menu's numbers say how strong the machines are") {
  constexpr std::array SPEEDS{86, 80, 74, 100, 70, 90, 82, 86};
  constexpr std::array JUMPS{80, 70, 100, 70, 100, 70, 90, 90};
  for (std::size_t machine = 0; machine < SPEEDS.size(); ++machine) {
    CAPTURE(machine);
    const auto ratings = ace::game::RatingsOf(static_cast<int>(machine));
    CHECK(ratings.speed == SPEEDS.at(machine));
    CHECK(ratings.jump == JUMPS.at(machine));
  }
}
