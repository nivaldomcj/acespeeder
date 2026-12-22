#include "assets/files/DataError.hpp"
#include "render/MadeFont.hpp"
#include "render/TestGpu.hpp"
#include "render/text/Text.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

using ace::assets::Picture;
using ace::render::Align;
using ace::render::FlatItem;
using ace::render::Font;
using ace::render::Letter;
using ace::render::PictureRenderer;
using ace::render::Scene;
using ace::render::TextLine;
using ace::render::TextWriter;
using ace::tests::MadeFont;
using ace::tests::TestGpu;
using Catch::Approx;

namespace {

  Font TheMadeFont() {
    return {MadeFont(), "made.ttf"};
  }

  // How much a drawn letter covers of a pixel, from 0 to 255.
  int Covered(const Letter& letter, std::size_t x, std::size_t y) {
    return letter.picture.pixels.at((y * letter.picture.width + x) *
                                    Picture::BYTES_PER_PIXEL);
  }

}  // namespace

TEST_CASE("a letter is as large as its cell asks for") {
  const Font font = TheMadeFont();
  CHECK(font.Advance('I', 100.0f) == Approx(40.0f));
  CHECK(font.Advance(' ', 100.0f) == Approx(50.0f));
  CHECK(font.Draw(' ', {.cell = 100.0f}).picture.pixels.empty());
  const Letter bar = font.Draw('I', {.cell = 100.0f});
  // 20 by 80 pixels, with a free one all around.
  CHECK(bar.picture.width == 22);
  CHECK(bar.picture.height == 82);
  CHECK(bar.left == 9.0f);
  CHECK(bar.top == -1.0f);
  CHECK(Covered(bar, 1, 1) == 255);
  CHECK(Covered(bar, 20, 80) == 255);
  CHECK(Covered(bar, 0, 40) == 0);
  CHECK(Covered(bar, 21, 40) == 0);
  // This one goes from 1.125 pixels to 3.375: what it covers of a pixel is
  // how much the pixel has of it.
  const Letter small = font.Draw('I', {.cell = 11.25f});
  CHECK(small.left == 0.0f);
  CHECK(Covered(small, 0, 5) == 0);
  CHECK(std::abs(Covered(small, 1, 5) - 223) <= 2);
  CHECK(Covered(small, 2, 5) == 255);
  CHECK(std::abs(Covered(small, 3, 5) - 96) <= 2);
}

TEST_CASE("a slanted letter leans to the right and stands on the line") {
  const Font font = TheMadeFont();
  const Letter bar = font.Draw('I', {.cell = 100.0f, .isSlanted = true});
  CHECK(bar.left == 9.0f);
  CHECK(bar.top == -1.0f);
  // 27 pixels farther right at the top, 80 pixels up.
  CHECK(bar.picture.width == 22 + 28);
  CHECK(Covered(bar, 2, 80) == 255);
  CHECK(Covered(bar, 2, 1) == 0);
  CHECK(Covered(bar, 46, 1) == 255);
}

TEST_CASE("what is not a font is refused") {
  CHECK_THROWS_AS(Font({}, "empty.ttf"), ace::assets::DataError);
  CHECK_THROWS_AS(Font(std::vector<std::uint8_t>(64, 7), "other.ttf"),
                  ace::assets::DataError);
}

TEST_CASE("a line of text stands on its point") {
  const TestGpu gpu;
  TextWriter writer(gpu.Get(), TheMadeFont());
  CHECK(writer.WidthOf("I I", 50.0f) == Approx(130.0f));
  const auto add = [&](Align align) {
    std::vector<FlatItem> flats;
    writer.Add(flats, {
                          .text = "I I",
                          .x = 200.0f,
                          .y = 30.0f,
                          .size = 50.0f,
                          .align = align,
                          .isSlanted = false,
                      });
    return flats;
  };
  const std::vector<FlatItem> left = add(Align::LEFT);
  // A space is not drawn.
  REQUIRE(left.size() == 2);
  CHECK(left.front().to.left == 209.0f);
  CHECK(left.front().to.top == 29.0f);
  CHECK(left.back().to.left == 209.0f + 90.0f);
  CHECK(add(Align::CENTER).front().to.left == 209.0f - 65.0f);
  CHECK(add(Align::RIGHT).front().to.left == 209.0f - 130.0f);

  // Twice as many pixels: the same place, drawn finer.
  writer.SetScale({.across = 2.0f, .down = 2.0f});
  const std::vector<FlatItem> sharp = add(Align::LEFT);
  CHECK(sharp.front().to.left == 209.5f);
  CHECK(sharp.front().from.right == 42.0f);
  CHECK(sharp.front().to.right == 209.5f + 21.0f);
}

TEST_CASE("a line of text is put on whole pixels across and down apart") {
  const TestGpu gpu;
  TextWriter writer(gpu.Get(), TheMadeFont());
  // Two of the screen's pixels to a unit across, one and a half down: the
  // letters are drawn for a cell of 150 pixels.
  writer.SetScale({.across = 2.0f, .down = 1.5f});
  const Letter bar = TheMadeFont().Draw('I', {.cell = 150.0f});
  const auto first = [&](Align align) {
    std::vector<FlatItem> flats;
    writer.Add(flats, {
                          .text = "I I",
                          .x = 200.0f,
                          .y = 30.0f,
                          .size = 50.0f,
                          .align = align,
                          .isSlanted = false,
                      });
    REQUIRE(!flats.empty());
    return flats.front();
  };
  // The line is 130 units wide at the letters' own size: 195 pixels.
  // It starts at 400 pixels, ends there, or is centred on them.
  for (const auto [align, start] : {
           std::pair{Align::LEFT, 400.0f},
           {Align::RIGHT, 400.0f - 195.0f},
           {Align::CENTER, std::round(400.0f - 97.5f)},
       }) {
    const FlatItem letter = first(align);
    CHECK(letter.to.left == Approx((start + bar.left) / 2.0f));
    CHECK(letter.to.top == Approx((45.0f + bar.top) / 1.5f));
    // One of its pixels to one of the screen's, both ways.
    CHECK((letter.to.right - letter.to.left) * 2.0f ==
          Approx(static_cast<float>(bar.picture.width)));
    CHECK((letter.to.bottom - letter.to.top) * 1.5f ==
          Approx(static_cast<float>(bar.picture.height)));
  }
}

TEST_CASE("text is drawn in its color over what is behind it") {
  const TestGpu gpu;
  TextWriter writer(gpu.Get(), TheMadeFont());
  Scene scene{.background = {.blue = 1.0f}};
  writer.Add(scene.flats, {
                              .text = "I",
                              .size = 50.0f,
                              .color = {.red = 1.0f, .green = 0.5f},
                              .isSlanted = false,
                          });
  const Picture picture = PictureRenderer(gpu.Get()).Draw(scene, 640, 480);
  const auto at = [&](std::size_t x, std::size_t y) {
    const auto pixel =
        picture.pixels.begin() + static_cast<std::ptrdiff_t>((y * 640 + x) * 4);
    return std::vector<int>(pixel, pixel + 3);
  };
  CHECK(at(9, 40) == std::vector{0, 0, 255});
  const std::vector<int> inside = at(10, 40);
  CHECK(inside.at(0) == 255);
  CHECK(std::abs(inside.at(1) - 128) <= 1);
  CHECK(inside.at(2) == 0);
  CHECK(at(30, 40) == std::vector{0, 0, 255});
  CHECK(at(20, 79).front() == 255);
  CHECK(at(20, 80).front() == 0);
}
