#pragma once

#include "assets/GameText.hpp"
#include "assets/extractor/ProgramMemory.hpp"

namespace ace::assets::extractor {

  // Reads the game's texts from AceSpeeder_window.exe: the English ones;
  // the port has no Japanese (docs/decisions.md).
  GameText ReadTexts(const ProgramMemory& program);

}  // namespace ace::assets::extractor
