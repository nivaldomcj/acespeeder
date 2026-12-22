#include "render/text/Text.hpp"

#include <cmath>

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

  float TextWriter::WidthOf(std::string_view text, float size) const {
    float width = 0.0f;
    for (const char letter : text) {
      width += font.Advance(letter, CellOf(size));
    }
    return width;
  }

  void TextWriter::Add(std::vector<FlatItem>& flats, const TextLine& line) {
    // The letters are drawn at the screen's pixels down; across they are
    // put on its whole pixels, which may be a hair more or fewer to a unit.
    const LetterShape shape{
        .cell = CellOf(line.size) * scale.down,
        .isSlanted = line.isSlanted,
    };
    float x = line.x * scale.across;
    const float width = WidthOf(line.text, line.size) * scale.down;
    if (line.align == Align::CENTER) {
      x -= width / 2.0f;
    } else if (line.align == Align::RIGHT) {
      x -= width;
    }
    const float y = std::round(line.y * scale.down);
    for (const char letter : line.text) {
      const Drawn& drawn = Find(letter, shape);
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
            .tint = line.color,
        });
      }
      x += font.Advance(letter, shape.cell);
    }
  }

  const TextWriter::Drawn& TextWriter::Find(char letter,
                                            const LetterShape& shape) {
    const auto [place, isNew] = letters.try_emplace({letter, shape});
    if (isNew) {
      const Letter drawn = font.Draw(letter, shape);
      place->second.left = drawn.left;
      place->second.top = drawn.top;
      if (!drawn.picture.pixels.empty()) {
        place->second.texture.emplace(*gpu, drawn.picture);
      }
    }
    return place->second;
  }

}  // namespace ace::render
