#pragma once

#include "game/Course.hpp"
#include "math/Orientation.hpp"
#include "math/Vector3.hpp"

namespace ace::game {

  // The middle of the road, from its left edge (0) to its right one (7).
  constexpr float ROAD_MIDDLE = 3.5f;

  // The place this far along the course (segment + how far along it) and
  // across the road, at this height above it. Original: 0x41d8c0.
  RoadPlace PlaceOnRoad(float position, float across, float height);

  // The place in the world. Original: 0x4079c0.
  math::Vector3 PositionInWorld(const Course& course, const RoadPlace& place);

  // Which way the road runs and leans at a place along it.
  // Original: 0x407d50.
  math::Orientation RoadOrientation(const Course& course,
                                    const RoadPlace& place);

  // The way the road runs there, but level and upright.
  // Original: 0x407f80.
  math::Orientation UprightOrientation(const Course& course,
                                       const RoadPlace& place);

}  // namespace ace::game
