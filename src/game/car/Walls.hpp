#pragma once

#include "game/car/CarState.hpp"
#include "game/course/Course.hpp"

#include <cstdint>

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

  // Where the sparks of a hit start, in the car's own directions; at a wall
  // its x sets the crash's pan too. Taken right after the hit, while the
  // car's position is still the last tick's: at a wall the original aims
  // from there at the road's own edge on that side, so mostly along the way
  // the car went. Original: 0x405995, 0x405c2e, 0x4064c3 and 0x40675c, in
  // the car's update; (0, 10, -5) for the ceiling and from outside the road.
  math::Vector3 SparksFrom(const Course& course, const CarState& car,
                           WallHit hit);

  // A wall's part of that, from the way to the road's edge in the car's own
  // directions. The original divides the length ahead by one that already
  // holds the side's new value. Original: 0x405a21.
  math::Vector3 WallSparksFrom(const math::Vector3& toEdge);

  // Works out whether a car is between the walls, has a road below it and
  // is still on the course. sides may be those of the segment it just left:
  // the original goes by them too. Original: 0x406b91, in the car's update.
  void FindRoad(const Course& course, const RoadSides& sides, CarState& car);

}  // namespace ace::game
