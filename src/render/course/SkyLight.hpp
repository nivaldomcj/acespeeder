#pragma once

#include "assets/formats/Picture.hpp"
#include "math/space/Vector3.hpp"
#include "render/gpu/Scene.hpp"

namespace ace::render {

  // The light that a course's sky sheds, which the original doesn't have:
  // there the course shows its textures' own colors under any sky, and the
  // machines have the same grey light.
  struct SkyLights {
    // For the course and the ground. A level road stays as bright as it was.
    Light course;
    // For what the original lights: as bright as its grey, in the sky's
    // colors and from its side.
    Light machines;
  };

  // Works it out from the pictures of the sky and of the ground, each as the
  // game has it, with the sky's lowest row first. original: the way the
  // original's light shines on this course.
  SkyLights LightsOf(const assets::Picture& sky, const assets::Picture& ground,
                     const math::Vector3& original);

}  // namespace ace::render
