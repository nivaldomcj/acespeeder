#pragma once

#include "render/text/Font.hpp"

namespace ace::render {

  // The font of the game's words: Tektur SemiBold, by Adam Jagosz, close to
  // the letters the original's artist used for its pictures. The program
  // carries it, so every system draws the same.
  Font LoadTekturFont();

}  // namespace ace::render
