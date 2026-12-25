#pragma once

#include "assets/formats/Picture.hpp"
#include "game/course/Course.hpp"
#include "math/space/Vector3.hpp"
#include "render/gpu/Scene.hpp"

#include <span>

namespace ace::render {

  // Some of a sky's triangles, and the picture on them.
  struct SkyPart {
    std::span<const Vertex> corners;
    const assets::Picture* picture = nullptr;
  };

  // What a machine mirrors, which the original doesn't have: all that is
  // around it, small and soft, in one round picture. Its middle is what is
  // straight above, and the farther from there the lower, to its rim, which
  // is straight below; x goes to its right edge and z to its bottom one.
  // Counted against the sky's brightest place, so that a night's shows as
  // much as a day's.
  // scale: how large the sky is drawn, from its middle on the ground.
  // horizon: the color where the sky ends, which goes over into the ground's
  // below it.
  assets::Picture MirroredSky(std::span<const SkyPart> sky,
                              const math::Vector3& scale, const Color& horizon,
                              const Color& ground);

  // How much of the sky there is over a machine at this place on this segment
  // of the course: 1 in the open and 0 in a tunnel, with a stretch at its ends
  // where one goes over into the other.
  float SkyOver(const game::Course& course, int segment,
                const math::Vector3& position);

}  // namespace ace::render
