#pragma once

#include "render/gpu/Scene.hpp"
#include "render/text/Font.hpp"
#include "render/text/TekturFont.hpp"
#include "render/text/Text.hpp"

namespace ace::tests {

  // What a line of text covers, in the font the game has.
  inline render::Rectangle InkOf(const render::TextLine& line) {
    static const render::Font FONT = render::LoadTekturFont();
    const float cell = 2.0f * line.size;
    float width = 0.0f;
    for (const char letter : line.text) {
      width += FONT.Advance(letter, cell) * line.stretch;
    }
    float left = line.x;
    if (line.align == render::Align::RIGHT) {
      left -= width;
    } else if (line.align == render::Align::CENTER) {
      left -= width / 2.0f;
    }
    const float bottom = line.y + cell * render::TEKTUR_LINE;
    const float height = cell * render::TEKTUR_CAPITAL;
    // So far to the right at the top (Font.cpp).
    constexpr float SLANT = 0.34f;
    return {
        .left = left,
        .top = bottom - height,
        .right = left + width + (line.isSlanted ? SLANT * height : 0.0f),
        .bottom = bottom,
    };
  }

}  // namespace ace::tests
