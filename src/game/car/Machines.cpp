#include "game/car/Machines.hpp"

#include "game/course/RaceSetup.hpp"

#include <array>
#include <cmath>
#include <cstddef>

namespace ace::game {

  namespace {

    // Original: 0x44c030, 0x44c050 and 0x44c070, from 0 to 1.
    constexpr std::array<MachineRatings, MACHINES> RATINGS{
        {
            {.speed = 80, .steering = 70, .jump = 70},
            {.speed = 40, .steering = 90, .jump = 40},
            {.speed = 60, .steering = 60, .jump = 80},
            {.speed = 100, .steering = 30, .jump = 60},
            {.speed = 30, .steering = 100, .jump = 90},
            {.speed = 70, .steering = 80, .jump = 30},
            {.speed = 50, .steering = 50, .jump = 50},
            {.speed = 90, .steering = 40, .jump = 100},
        },
    };

  }  // namespace

  MachineRatings RatingsOf(int machine) {
    return RATINGS.at(static_cast<std::size_t>(machine));
  }

  int SteeringPercentOf(int machine) {
    // The middle of the ratings, from 30 to 100, steers as the original; the
    // ends are this far from it. With much less than 75 % some courses can't
    // be driven to their end.
    constexpr double MIDDLE = 65.0;
    constexpr double TO_THE_ENDS = 35.0;
    constexpr double SPREAD = 25.0;
    const double off = RatingsOf(machine).steering - MIDDLE;
    return ORIGINAL_STEERING +
           static_cast<int>(std::round(off * SPREAD / TO_THE_ENDS));
  }

}  // namespace ace::game
