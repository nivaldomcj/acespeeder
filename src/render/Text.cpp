#include "render/Text.hpp"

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

  void TextWriter::SetScale(float newScale) {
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
    const LetterShape shape{
        .cell = CellOf(line.size) * scale,
        .isSlanted = line.isSlanted,
    };
    float x = line.x * scale;
    const float width = WidthOf(line.text, line.size) * scale;
    if (line.align == Align::CENTER) {
      x -= width / 2.0f;
    } else if (line.align == Align::RIGHT) {
      x -= width;
    }
    const float y = std::round(line.y * scale);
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
                    .left = left / scale,
                    .top = top / scale,
                    .right = (left + texture.Width()) / scale,
                    .bottom = (top + texture.Height()) / scale,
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
