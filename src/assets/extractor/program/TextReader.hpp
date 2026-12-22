#pragma once

#include "assets/extractor/program/ProgramMemory.hpp"
#include "assets/formats/GameText.hpp"

namespace ace::assets::extractor {

  // Reads the game's texts from AceSpeeder_window.exe: the English ones;
  // the port has no Japanese (docs/decisions.md).
  GameText ReadTexts(const ProgramMemory& program);

}  // namespace ace::assets::extractor
