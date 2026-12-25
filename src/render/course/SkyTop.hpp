#pragma once

#include "assets/formats/Model.hpp"
#include "render/gpu/Scene.hpp"

#include <vector>

namespace ace::render {

  // The game's model of a sky is a ring of walls that lean inwards, with the
  // clouds on them, and a flat lid on top that has one color only.
  struct DividedSky {
    // Up to about half of the sky's height, as it is.
    std::vector<Vertex> around;
    // The rest and the lid. One picture lies flat on all of it, as seen from
    // high above: x goes to its right edge and z to its bottom one.
    // scripts/enlarge/skies.py makes it so.
    std::vector<Vertex> above;
  };

  DividedSky DivideSky(const assets::Model& sky);

  // All of it, with only the clouds' picture.
  std::vector<Vertex> WholeSky(const assets::Model& sky);

}  // namespace ace::render
