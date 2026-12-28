#pragma once

#include "game/player/SaveData.hpp"
#include "render/models/ModelCache.hpp"

namespace ace::viewer {

  // How everything is drawn. At the start it has the original's look, to
  // compare it with that, except for the glow.
  struct ShownLook {
    render::TextureSet textures = render::TextureSet::ORIGINAL;
    game::Detail detail{
        .skyLight = false,
        .reflections = false,
        .shadows = game::Shadows::LEGACY,
    };
    // One that stands on a course's road, from 1 to 8, or 0 for none.
    int machine = 0;

    bool operator==(const ShownLook&) const = default;
  };

}  // namespace ace::viewer
