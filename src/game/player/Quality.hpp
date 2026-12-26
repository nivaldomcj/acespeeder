#pragma once

#include "game/player/SaveData.hpp"

#include <cstdint>

namespace ace::game {

  // How the graphics are set, all at once.
  enum class Quality : std::uint8_t {
    // As the game looked in 2005: nothing of ours.
    ORIGINAL,
    LOW,
    MEDIUM,
    HIGH,
    ULTRA,
    // The player's own, in any other way.
    CUSTOM,
  };

  // All but CUSTOM.
  constexpr int PRESETS = 5;

  // Which one they are now. It isn't kept anywhere: whoever changes one of them
  // by hand is at CUSTOM at once.
  Quality QualityOf(const Graphics& graphics);

  // The graphics of a preset.
  Graphics PresetOf(Quality quality);

}  // namespace ace::game
