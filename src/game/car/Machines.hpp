#pragma once

namespace ace::game {

  // What the menu says of a machine, each out of 100.
  struct MachineRatings {
    int speed = 0;
    int steering = 0;
    int jump = 0;
  };

  MachineRatings RatingsOf(int machine);

  // How sharply a machine turns in the player's hands, in percent of the
  // original's (RaceSetup::steeringPercent). The original only shows its
  // rating.
  int SteeringPercentOf(int machine);

}  // namespace ace::game
