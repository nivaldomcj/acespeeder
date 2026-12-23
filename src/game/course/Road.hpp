#pragma once

#include "game/course/Course.hpp"
#include "math/space/Orientation.hpp"
#include "math/space/Pose.hpp"
#include "math/space/Vector3.hpp"

namespace ace::game {

  // The middle of the road, from its left edge (0) to its right one (7).
  constexpr float ROAD_MIDDLE = 3.5f;

  // The lane between the outline's two middle corners is the whole road the
  // cars drive on. Its walls stand on the lanes next to it.
  constexpr int ROAD_LANE = 3;

  // The place this far along the course (segment + how far along it) and
  // across the road, at this height above it. Original: 0x41d8c0.
  RoadPlace PlaceOnRoad(float position, float across, float height);

  // The place in the world. Original: 0x4079c0.
  math::Vector3 PositionInWorld(const Course& course, const RoadPlace& place);

  // Where something stands at a place on the road, facing along it.
  math::Pose PoseOnRoad(const Course& course, const RoadPlace& place);

  // Where the sign with the game's name stands, over the start line.
  // Original: 0x4189de, in Course_Setup.
  math::Pose PlaceOfStartSign(const Course& course);

  // The road's middle half way along a segment, and how far its ends are
  // from there. That leaves out the road's width. Original: 0x40b640.
  struct Reach {
    math::Vector3 middle;
    float radius = 0.0f;
  };
  Reach ReachOf(const Course& course, int segment);

  // How wide the road between the walls is there.
  double RoadWidth(const Course& course, const RoadPlace& place);

  // How far the road goes on from a place to its nearer side, its walls
  // counted in. It is below 0 beside the road.
  float RoomBeside(const Course& course, const RoadPlace& place);

  // Where a move in world units takes something from a place on the road, as
  // the road runs there. It stays in its segment: the result can lie before
  // its start or past its end. Original: 0x4083f0.
  RoadPlace Moved(const Course& course, const RoadPlace& place,
                  const math::Vector3& move);

  // Goes over into the next or the previous segment when a place has left
  // its own. It stays where it is in the world, even where the road changes
  // its outline. Returns 1 when it passed the course's start, -1 when it
  // went back over it, or else 0. Original: 0x406a22, in the car's update.
  int ChangeSegment(const Course& course, RoadPlace& place);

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
