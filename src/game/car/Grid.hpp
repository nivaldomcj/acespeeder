#pragma once

#include "game/car/Car.hpp"
#include "game/course/Course.hpp"

#include <vector>

namespace ace::game {

  // The player's car and the seven others.
  constexpr int CARS = 8;

  // The cars as a race puts them before its fly-by, all driving themselves
  // as machine 7: the player's first, at the course's start with the power
  // it has left, and seven others spread out ahead of it.
  // Original: 0x417ed4 to 0x4181d6, in Course_Setup.
  std::vector<Car> LineUp(const Course& course, float power);

  // The course demo's car, which drives itself from halfway along the last
  // segment but one. Original: 0x417137, in ReplayView_Init.
  Car DemoCar(const Course& course);

  // The player's place in the race, from 1: one more than the others ahead
  // of it, by laps and how far along the course. Original: 0x407280.
  int PlaceInRace(const Course& course, const std::vector<Car>& cars);

}  // namespace ace::game
