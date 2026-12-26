#pragma once

#include "assets/formats/Model.hpp"
#include "assets/formats/Picture.hpp"

namespace ace::render {

  // How far the picture of a soft shadow reaches from its middle, in the
  // model's own units. A machine's is a little more than one.
  constexpr float SOFT_SHADOW_REACH = 2.75f;

  // What light a flat shadow model takes away around it, as if from a wide
  // sky: white where all of it is gone, and black where none is. Seen from
  // above, with x to the right and z to the bottom.
  assets::Picture SoftShadowOf(const assets::Model& shadow);

}  // namespace ace::render
