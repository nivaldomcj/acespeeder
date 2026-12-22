#pragma once

#include "render/text/Font.hpp"

namespace ace::render {

  // The letters of an IBM PC's VGA card, as VileR drew them again for his
  // Ultimate Oldschool PC Font Pack (Px437 IBM VGA 8x16): the program
  // carries the font. A letter is 8 of its pixels wide in a cell of 16, and
  // they are whole pixels in a cell of 16 or a multiple of it.
  Font LoadVgaFont();

}  // namespace ace::render
