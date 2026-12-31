#include "game/player/Quality.hpp"

#include <cassert>

namespace ace::game {

  Quality QualityOf(const Graphics& graphics) {
    for (int preset = 0; preset < PRESETS; ++preset) {
      const auto quality = static_cast<Quality>(preset);
      if (PresetOf(quality) == graphics) {
        return quality;
      }
    }
    return Quality::CUSTOM;
  }

  Graphics PresetOf(Quality quality) {
    assert(quality != Quality::CUSTOM);
    switch (quality) {
      case Quality::ORIGINAL:
        return {
            .smoothing = 0,
            .glow = false,
            .enlargedTextures = false,
            .skyLight = false,
            .reflections = false,
            .shadows = Shadows::LEGACY,
            .speedEffects = SpeedEffects::OFF,
            .damageSmoke = false,
        };
      case Quality::LOW:
        return {
            .smoothing = 0,
            .glow = false,
            .shadows = Shadows::SOFT,
            .speedEffects = SpeedEffects::OFF,
        };
      case Quality::MEDIUM:
        return {.shadows = Shadows::SOFT};
      case Quality::ULTRA:
        return {.smoothing = 2, .shadows = Shadows::EVERYTHING};
      case Quality::HIGH:
      case Quality::CUSTOM:
        break;
    }
    return {.smoothing = 1, .shadows = Shadows::MACHINES};
  }

}  // namespace ace::game
