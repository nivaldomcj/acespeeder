#pragma once

#include "game/Course.hpp"
#include "math/Orientation.hpp"
#include "math/Vector3.hpp"
#include "render/Scene.hpp"

#include <span>
#include <vector>

namespace ace::render {

  // A stretch of road that shines in another color, the most in its middle.
  // The original picks a few at random for every race.
  struct TintedStretch {
    // Segment + how far along it.
    float begin = 0.0f;
    float end = 0.0f;
    // Added to the road's color, a fifth of it at most.
    Color change;
  };

  // What one segment of a course looks like, as triangles.
  struct RoadPiece {
    std::vector<Vertex> textured;
    // The dark ends where the road's outline changes, which have no texture.
    std::vector<Vertex> plain;
    // The road's middle half way along, and how far its ends are from there.
    // That leaves out the road's width, as in the original, which uses it
    // only to see what is near. Original: 0x40b640.
    math::Vector3 middle;
    float radius = 0.0f;
  };

  // Whether the original draws a piece with this middle and radius for a
  // viewer at this place.
  bool InSight(const math::Vector3& middle, float radius,
               const math::Vector3& viewer);

  // Which way the light of a race points: down from the right, for someone
  // who looks along the road at the course's start.
  math::Orientation CourseLight(const game::Course& course);

  // Builds the road of a course, a piece for each of its segments.
  // Original: 0x408590.
  std::vector<RoadPiece> BuildRoad(const game::Course& course,
                                   std::span<const TintedStretch> tinted = {});

}  // namespace ace::render
