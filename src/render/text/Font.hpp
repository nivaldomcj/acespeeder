#pragma once

#include "assets/formats/Picture.hpp"

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace ace::render {

  // How a letter is drawn. Its cell is the height from the highest part of
  // any letter to the lowest one of any other, in pixels, as Windows counts
  // a font's size.
  struct LetterShape {
    float cell = 0.0f;
    bool isSlanted = false;
    // How many times wider it is than the font has it.
    float stretch = 1.0f;

    auto operator<=>(const LetterShape&) const = default;
  };

  // A drawn letter: white, as see-through as its edges are.
  struct Letter {
    // Empty for a space.
    assets::Picture picture;
    // From where the letter begins on its line to the picture's left edge,
    // and from the cell's top to its top edge, in pixels.
    float left = 0.0f;
    float top = 0.0f;
  };

  // The letters of a TrueType font.
  class Font {
  public:
    // Takes a whole font file, from a source we trust: the library that
    // reads it doesn't check it much. Throws DataError with the name when
    // it isn't a font.
    Font(std::vector<std::uint8_t> file, std::string_view name);
    Font(Font&& other) noexcept;
    Font& operator=(Font&& other) noexcept;
    Font(const Font&) = delete;
    Font& operator=(const Font&) = delete;
    ~Font();

    // How far the next letter is, in pixels, unless they are stretched.
    [[nodiscard]] float Advance(char letter, float cell) const;

    [[nodiscard]] Letter Draw(char letter, const LetterShape& shape) const;

  private:
    struct Reader;

    std::vector<std::uint8_t> file;
    std::unique_ptr<Reader> reader;
  };

}  // namespace ace::render
