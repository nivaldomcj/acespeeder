#pragma once

#include "game/course/Course.hpp"
#include "game/course/CourseDressing.hpp"
#include "math/space/Orientation.hpp"
#include "math/space/Vector3.hpp"
#include "render/gpu/Scene.hpp"

#include <limits>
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
  };

  // Which way the light of a race points: down from the right, for someone
  // who looks along the road at the course's start.
  math::Orientation CourseLight(const game::Course& course);

  // For a mesh that lies on the road: as flat as the original's, however far
  // that is from the curve the game drives on.
  constexpr float ANY_DISTANCE = std::numeric_limits<float>::infinity();

  // Builds the road of a course, a piece for each of its segments. farthest:
  // how many units its triangles may be from the curve the game drives on, or
  // nearly. The original's rows, some 300 units long, are up to 31 off where
  // a road twists. Original: 0x408590.
  std::vector<RoadPiece> BuildRoad(const game::Course& course,
                                   std::span<const TintedStretch> tinted = {},
                                   float farthest = ANY_DISTANCE);

}  // namespace ace::render
