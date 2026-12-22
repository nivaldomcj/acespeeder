#pragma once

#include "game/course/Course.hpp"
#include "game/course/CourseDressing.hpp"
#include "game/course/Road.hpp"
#include "math/space/Orientation.hpp"
#include "math/space/Vector3.hpp"
#include "render/gpu/Scene.hpp"

#include <span>
#include <vector>

namespace ace::render {

  // The game picks a few at random for every race; the change's x, y and z
  // are red, green and blue.
  using game::TintedStretch;

  // What one segment of a course looks like, as triangles.
  struct RoadPiece {
    std::vector<Vertex> textured;
    // The dark ends where the road's outline changes, which have no texture.
    std::vector<Vertex> plain;
    // To see whether it is near.
    game::Reach reach;
  };

  // Whether the original draws a piece that reaches this far for a viewer at
  // this place.
  bool InSight(const game::Reach& reach, const math::Vector3& viewer);

  // Which way the light of a race points: down from the right, for someone
  // who looks along the road at the course's start.
  math::Orientation CourseLight(const game::Course& course);

  // Builds the road of a course, a piece for each of its segments.
  // Original: 0x408590.
  std::vector<RoadPiece> BuildRoad(const game::Course& course,
                                   std::span<const TintedStretch> tinted = {});

}  // namespace ace::render
