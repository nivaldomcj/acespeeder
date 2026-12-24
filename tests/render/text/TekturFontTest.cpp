#include "render/text/Font.hpp"
#include "render/text/TekturFont.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using ace::render::Font;
using ace::render::Letter;
using ace::render::LoadTekturFont;
using Catch::Approx;

TEST_CASE("the game's words are Tektur SemiBold, which the program carries") {
  const Font font = LoadTekturFont();
  // A cell of 130 pixels is a tenth of its 1300 units.
  CHECK(font.Advance('A', 130.0f) == Approx(65.4f));
  CHECK(font.Advance('W', 130.0f) == Approx(85.6f));
  const Letter bar = font.Draw('H', {.cell = 130.0f});
  // 70 pixels high and 56 wide, a free pixel all around, standing on the
  // line 100 pixels under the cell's top.
  CHECK(bar.picture.height == 72);
  CHECK(bar.picture.width == 58);
  CHECK(bar.top == 29.0f);
  CHECK(ace::render::TEKTUR_CAPITAL == Approx(70.0f / 130.0f));
  CHECK(ace::render::TEKTUR_LINE == Approx(100.0f / 130.0f));
}
