#pragma once

#include "assets/formats/Picture.hpp"
#include "render/gpu/Scene.hpp"

namespace ace::render {

  // Where the ground meets the sky. The game's pictures of a sky have its
  // lowest row first, and their lowest rows are black, which showed as a
  // strip between the two.

  // The mean color of a picture's rows between two parts of its height, at
  // least of the first of them.
  Color ColorOfRows(const assets::Picture& picture, float from, float to);

  // The color of the sky just over that.
  Color HorizonOf(const assets::Picture& sky);

  // The color of its highest clouds.
  Color CloudsOf(const assets::Picture& sky);

  // The sky with its lowest part going over into that color. Straight above,
  // the game's sky is closed with one of its picture's last rows; where those
  // are black over brighter clouds, which looked like a hole, they go over
  // into the clouds' color.
  assets::Picture HazySky(const assets::Picture& sky);

}  // namespace ace::render
