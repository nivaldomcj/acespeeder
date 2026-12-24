#include "render/text/Text.hpp"

#include "render/text/Rim.hpp"

#include <cmath>
#include <optional>

namespace ace::render {

  namespace {

    // In the screen's units.
    constexpr float CellOf(float size) {
      return 2.0f * size;
    }

  }  // namespace

  TextWriter::TextWriter(const Gpu& gpu, Font font)
      : gpu(&gpu), font(std::move(font)) {}

  void TextWriter::SetScale(PixelScale newScale) {
    if (newScale != scale) {
      scale = newScale;
      letters.clear();
    }
  }

  float TextWriter::WidthOf(std::string_view text, float size,
                            float stretch) const {
    float width = 0.0f;
    for (const char letter : text) {
      width += font.Advance(letter, CellOf(size)) * stretch;
    }
    return width;
  }

  void TextWriter::Add(std::vector<FlatItem>& flats, const TextLine& line) {
    // The letters are drawn at the screen's pixels down; across they are
    // put on its whole pixels, which may be a hair more or fewer to a unit.
    const LetterShape shape{
        .cell = CellOf(line.size) * scale.down,
        .isSlanted = line.isSlanted,
        .stretch = line.stretch,
    };
    float start = line.x * scale.across;
    const float width =
        WidthOf(line.text, line.size, line.stretch) * scale.down;
    if (line.align == Align::CENTER) {
      start -= width / 2.0f;
    } else if (line.align == Align::RIGHT) {
      start -= width;
    }
    const float y = std::round(line.y * scale.down);
    const auto addAll = [&](const std::optional<float>& rim,
                            const Color& color) {
      float x = start;
      for (const char letter : line.text) {
        const Drawn& drawn =
            Find({.letter = letter, .shape = shape, .rim = rim});
        if (drawn.texture) {
          // On whole pixels, where the letter was drawn for.
          const float left = std::round(x) + drawn.left;
          const float top = y + drawn.top;
          const Texture& texture = *drawn.texture;
          flats.push_back({
              .texture = &texture,
              .from = {.right = texture.Width(), .bottom = texture.Height()},
              .to =
                  {
                      .left = left / scale.across,
                      .top = top / scale.down,
                      .right = (left + texture.Width()) / scale.across,
                      .bottom = (top + texture.Height()) / scale.down,
                  },
              .tint = color,
          });
        }
        x += font.Advance(letter, shape.cell) * line.stretch;
      }
    };
    // First, or a letter's edge would lie over the letter before it.
    if (line.rim > 0.0f) {
      addAll(line.rim * scale.down, WHITE);
    }
    addAll(std::nullopt, line.color);
  }

  const TextWriter::Drawn& TextWriter::Find(const Look& look) {
    const auto [place, isNew] = letters.try_emplace(look);
    if (isNew) {
      Letter drawn = font.Draw(look.letter, look.shape);
      if (look.rim) {
        drawn = RimOf(drawn, *look.rim);
      }
      place->second.left = drawn.left;
      place->second.top = drawn.top;
      if (!drawn.picture.pixels.empty()) {
        place->second.texture.emplace(*gpu, drawn.picture);
      }
    }
    return place->second;
  }

}  // namespace ace::render
