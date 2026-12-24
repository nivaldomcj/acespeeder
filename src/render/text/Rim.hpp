#pragma once

#include "render/text/Font.hpp"

namespace ace::render {

  // The dark edge around our words and our map, which keeps them apart from a
  // bright sky: how wide it is, in the screen's units, and how much it covers.
  constexpr float RIM = 1.1f;
  constexpr float RIM_COVERS = 0.6f;

  // The picture of such an edge, so many pixels wide, to be drawn under its
  // letter. Nothing for a space.
  Letter RimOf(const Letter& letter, float width);

}  // namespace ace::render
