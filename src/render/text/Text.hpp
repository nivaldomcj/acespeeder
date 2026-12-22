#pragma once

#include "render/gpu/Renderer.hpp"
#include "render/gpu/Scene.hpp"
#include "render/text/Font.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ace::render {

  // Which part of a line of text stands on its point.
  enum class Align : std::uint8_t { LEFT, CENTER, RIGHT };

  // One line of text, as the original asks for it. Original: 0x410e00.
  struct TextLine {
    std::string text;
    // In the screen's units (Scene.hpp); y is the top of the letters' cell.
    float x = 0.0f;
    float y = 0.0f;
    // Half as high as the cell.
    float size = 0.0f;
    Color color = WHITE;
    Align align = Align::LEFT;
    bool isSlanted = true;

    bool operator==(const TextLine&) const = default;
  };

  // Writes text. Every letter is drawn once for each size, at the real
  // screen's pixels, so it is as sharp as it can be. The Gpu must outlive
  // it.
  class TextWriter {
  public:
    TextWriter(const Gpu& gpu, Font font);

    // So many of the real screen's pixels make one unit from now on. What
    // was added to a scene at another scale must not be drawn any more.
    void SetScale(PixelScale newScale);

    // How wide a text is, in the screen's units.
    [[nodiscard]] float WidthOf(std::string_view text, float size) const;

    void Add(std::vector<FlatItem>& flats, const TextLine& line);

  private:
    struct Drawn {
      // None for a space.
      std::optional<Texture> texture;
      float left = 0.0f;
      float top = 0.0f;
    };

    const Drawn& Find(char letter, const LetterShape& shape);

    const Gpu* gpu;
    Font font;
    PixelScale scale;
    std::map<std::pair<char, LetterShape>, Drawn> letters;
  };

}  // namespace ace::render
