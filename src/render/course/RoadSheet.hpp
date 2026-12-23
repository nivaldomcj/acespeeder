#pragma once

#include "assets/formats/Picture.hpp"
#include "render/gpu/Scene.hpp"

namespace ace::render {

  // The surface with the green lamp, which the walls of tunnels have, as a
  // course counts them.
  constexpr int LAMP_SURFACE = 4;

  // The road's texture. The original's sheet has its ten surfaces side by
  // side and one over the other, which would run into each other in the
  // sheet's smaller sizes. On ours they stand in one row, with room on both
  // sides where their edges go on, and repeat downwards as along the road.
  // A pixel's fourth number says how much it shines: only the green lamps do.
  assets::Picture RoadSheet(const assets::Picture& original);

  // Moves a corner's place on the original's sheet to the same on ours. It
  // must be inside a surface, not on its edge.
  void MoveToRoadSheet(Vertex& corner);

}  // namespace ace::render
