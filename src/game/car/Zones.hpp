#pragma once

#include "game/car/CarState.hpp"
#include "game/course/Course.hpp"

namespace ace::game {

  // Starts what a zone does when the car is in one, close to the ground.
  // Returns whether it is. Original: 0x405212, in the car's update.
  bool EnterZone(const Course& course, CarState& car);

  // Goes on with the push of a boost pad or a jump. Original: 0x404ba0, in
  // the car's update.
  void PushByZone(CarState& car);

  // Takes the car one tick further off a ramp. Returns false when it isn't
  // on such a flight, or the flight has just ended.
  // Original: 0x404bbd, in the car's update, and 0x41a190.
  bool FlyOffRamp(const Course& course, CarState& car);

}  // namespace ace::game
