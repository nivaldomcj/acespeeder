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

  // How far along the course something is that was at position (segment +
  // how far along it) and followed the middle of the road for a distance in
  // world units, small against a segment's length. Past the end it goes on
  // from the start.
  float AlongRoad(const Course& course, float position, float distance);

  // Which way the road runs and leans at a place along it.
  // Original: 0x407d50.
  math::Orientation RoadOrientation(const Course& course,
                                    const RoadPlace& place);

  // The way the road runs there, but level and upright.
  // Original: 0x407f80.
  math::Orientation UprightOrientation(const Course& course,
                                       const RoadPlace& place);

}  // namespace ace::game
