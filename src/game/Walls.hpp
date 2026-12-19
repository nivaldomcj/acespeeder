#pragma once

#include "game/CarState.hpp"
#include "game/Course.hpp"

#include <cstdint>
#include <optional>

namespace ace::game {

  // How a car met the road's walls in one tick.
  enum class WallHit : std::uint8_t {
    NONE,
    LEFT,
    RIGHT,
    CEILING,
    // From outside the road: it only stays out.
    OUTSIDE,
  };

  // What stands beside the road at a car's place, as parts of the road's
  // width there.
  struct RoadSides {
    // How close to a wall the car's middle comes.
    float clearance = 0.0f;
    float wallWidth = 0.0f;
  };

  RoadSides SidesAt(const Course& course, const RoadPlace& place);

  // The height at which a car drives on a road.
  constexpr float DRIVING_HEIGHT = 20.0f;

  // Keeps a car that has moved on the road, under a tunnel's ceiling and off
  // the walls; hitting one costs it speed, thrust and power.
  // Original: 0x4057fd, in the car's update.
  WallHit KeepOffWalls(const Course& course, const RoadSides& sides,
                       CarState& car);

  // The way from a car to the wall it has hit, in the world and one unit
  // long. None for the ceiling, and from outside the road.
  std::optional<math::Vector3> TowardsWall(const Course& course,
                                           const CarState& car, WallHit hit);

  // Works out whether a car is between the walls, has a road below it and
  // is still on the course. sides may be those of the segment it just left:
  // the original goes by them too. Original: 0x406b91, in the car's update.
  void FindRoad(const Course& course, const RoadSides& sides, CarState& car);

}  // namespace ace::game
