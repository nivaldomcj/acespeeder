#pragma once

#include "game/course/RaceSetup.hpp"

namespace ace::game {

  // What the menu says of a machine, each out of 100.
  struct MachineRatings {
    int speed = 0;
    int steering = 0;
    int jump = 0;
  };

  MachineRatings RatingsOf(int machine);

  // How strong a machine is in the player's hands (RaceSetup::strength). In the
  // original the strongest takes a sixth less time than the weakest.
  MachineStrength StrengthOf(int machine);

  // How sharply a machine turns in the player's hands, in percent of the
  // original's (RaceSetup::steeringPercent). The original only shows its
  // rating.
  int SteeringPercentOf(int machine);

}  // namespace ace::game
