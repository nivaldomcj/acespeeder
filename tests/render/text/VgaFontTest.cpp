#include "assets/formats/Picture.hpp"
#include "render/text/Font.hpp"
#include "render/text/VgaFont.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>

using ace::assets::Picture;
using ace::render::Font;
using ace::render::Letter;
using ace::render::LoadVgaFont;

TEST_CASE("the VGA font's letters are 8 of its pixels wide") {
  const Font font = LoadVgaFont();
  CHECK(font.Advance('A', 16.0f) == 8.0f);
  CHECK(font.Advance('.', 16.0f) == 8.0f);
  CHECK(font.Advance('W', 32.0f) == 16.0f);
}

TEST_CASE("the VGA font's letters cover whole pixels at its sizes") {
  const Font font = LoadVgaFont();
  for (const std::size_t pixel : {1U, 2U, 3U}) {
    const auto cell = static_cast<float>(16 * pixel);
    const Letter letter = font.Draw('H', {.cell = cell});
    // 7 of the font's pixels wide and 10 high, a free pixel all around.
    CHECK(letter.picture.width == 7 * pixel + 2);
    CHECK(letter.picture.height == 10 * pixel + 2);
    // Standing on the line 12 of its pixels under the cell's top.
    CHECK(letter.top == static_cast<float>(2 * pixel) - 1.0f);
    std::size_t full = 0;
    for (std::size_t i = 0; i < letter.picture.pixels.size();
         i += Picture::BYTES_PER_PIXEL) {
      const auto much = letter.picture.pixels.at(i);
      CHECK((much == 0 || much == 255));
      full += much == 255 ? 1 : 0;
    }
    // Two posts of 2 by 10 and a bar of 3 by 1 between them.
    CHECK(full == 43 * pixel * pixel);
  }
}
