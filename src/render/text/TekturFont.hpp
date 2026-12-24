#pragma once

#include "render/text/Font.hpp"

namespace ace::render {

  // The font of the game's words: Tektur SemiBold, by Adam Jagosz, close to
  // the letters the original's artist used for its pictures. The program
  // carries it, so every system draws the same.
  Font LoadTekturFont();

  // Parts of its cell: how high a capital or a digit is, and how far the line
  // they stand on is under the cell's top.
  constexpr float TEKTUR_CAPITAL = 70.0f / 130.0f;
  constexpr float TEKTUR_LINE = 100.0f / 130.0f;

}  // namespace ace::render
