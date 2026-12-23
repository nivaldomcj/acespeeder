#pragma once

#include "assets/formats/Picture.hpp"
#include "render/gpu/Scene.hpp"

namespace ace::render {

  // Where the ground meets the sky. The game's pictures of a sky have its
  // lowest row first, and their lowest rows are black, which showed as a
  // strip between the two.

  // The color of the sky just over that.
  Color HorizonOf(const assets::Picture& sky);

  // The sky with its lowest part going over into that color.
  assets::Picture HazySky(const assets::Picture& sky);

}  // namespace ace::render
