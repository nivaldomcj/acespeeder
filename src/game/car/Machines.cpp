#include "game/car/Machines.hpp"

#include "game/course/RaceSetup.hpp"

#include <array>
#include <cmath>
#include <cstddef>

namespace ace::game {

  namespace {

    // Of each machine, what it does and what the menu says of its steering.
    // The original's have from 2.55 to 3 of thrust, 6 to 10 of boost and 3 to
    // 5 of jump (Car.cpp, Zones.cpp), which leaves some without a chance.
    struct Machine {
      MachineStrength strength;
      // Out of 100. Original: 0x44c050, from 0 to 1.
      int steering = 0;
    };
    constexpr std::array<Machine, MACHINES> ALL{
        {
            {
                .strength = {.topThrust = 2.88f, .boost = 8.0f, .jump = 4.0f},
                .steering = 70,
            },
            {
                .strength = {.topThrust = 2.85f, .boost = 7.0f, .jump = 3.5f},
                .steering = 90,
            },
            {
                .strength = {.topThrust = 2.82f, .boost = 10.0f, .jump = 5.0f},
                .steering = 60,
            },
            {
                .strength = {.topThrust = 2.95f, .boost = 7.0f, .jump = 3.5f},
                .steering = 30,
            },
            {
                .strength = {.topThrust = 2.80f, .boost = 10.0f, .jump = 5.0f},
                .steering = 100,
            },
            {
                .strength = {.topThrust = 2.90f, .boost = 7.0f, .jump = 3.5f},
                .steering = 80,
            },
            {
                .strength = {.topThrust = 2.86f, .boost = 9.0f, .jump = 4.5f},
                .steering = 50,
            },
            {
                .strength = {.topThrust = 2.88f, .boost = 9.0f, .jump = 4.5f},
                .steering = 40,
            },
        },
    };

    const Machine& Of(int machine) {
      return ALL.at(static_cast<std::size_t>(machine));
    }

  }  // namespace

  MachineRatings RatingsOf(int machine) {
    // The strongest of each is 100. The thrusts are so close that in
    // proportion their bars would all look the same: 0.15 less is 70.
    constexpr double BEST_THRUST = 2.95;
    constexpr double FOR_THRUST = 200.0;
    constexpr double FOR_JUMP = 20.0;
    const auto& [strength, steering] = Of(machine);
    return {
        .speed = static_cast<int>(std::round(
            100.0 - (BEST_THRUST - strength.topThrust) * FOR_THRUST)),
        .steering = steering,
        .jump = static_cast<int>(std::round(strength.jump * FOR_JUMP)),
    };
  }

  MachineStrength StrengthOf(int machine) {
    return Of(machine).strength;
  }

  int SteeringPercentOf(int machine) {
    // The middle of the ratings, from 30 to 100, steers as the original; the
    // ends are this far from it. With much less than 75 % some courses can't
    // be driven to their end.
    constexpr double MIDDLE = 65.0;
    constexpr double TO_THE_ENDS = 35.0;
    constexpr double SPREAD = 25.0;
    const double off = Of(machine).steering - MIDDLE;
    return ORIGINAL_STEERING +
           static_cast<int>(std::round(off * SPREAD / TO_THE_ENDS));
  }

}  // namespace ace::game
