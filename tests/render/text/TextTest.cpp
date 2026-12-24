#include "assets/files/DataError.hpp"
#include "render/MadeFont.hpp"
#include "render/TestGpu.hpp"
#include "render/text/Rim.hpp"
#include "render/text/Text.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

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

TEST_CASE("a letter can be wider than the font has it") {
  const Font font = TheMadeFont();
  const Letter bar = font.Draw('I', {.cell = 100.0f, .stretch = 1.5f});
  // From 15 to 45 pixels, and as high as ever.
  CHECK(bar.picture.width == 32);
  CHECK(bar.picture.height == 82);
  CHECK(bar.left == 14.0f);
  CHECK(bar.top == -1.0f);
  CHECK(Covered(bar, 30, 40) == 255);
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

TEST_CASE("a stretched line of text has its letters farther apart") {
  const TestGpu gpu;
  TextWriter writer(gpu.Get(), TheMadeFont());
  CHECK(writer.WidthOf("I I", 50.0f, 1.5f) == Approx(195.0f));
  std::vector<FlatItem> flats;
  writer.Add(flats, {
                        .text = "I I",
                        .x = 200.0f,
                        .size = 50.0f,
                        .align = Align::RIGHT,
                        .isSlanted = false,
                        .stretch = 1.5f,
                    });
  REQUIRE(flats.size() == 2);
  // It ends at its point: the second letter's 60 units before it.
  CHECK(flats.back().to.left == Approx(200.0f - 60.0f + 14.0f));
  CHECK(flats.front().to.left == Approx(flats.back().to.left - 135.0f));
}

TEST_CASE("text has a dark edge around it where it is asked for") {
  const TestGpu gpu;
  TextWriter writer(gpu.Get(), TheMadeFont());
  const float scale = GENERATE(1.0f, 2.0f);
  CAPTURE(scale);
  writer.SetScale({.across = scale, .down = scale});
  constexpr float RIM = 2.0f;
  Scene scene{.background = {.green = 1.0f}};
  // Bars from 100 to 120 and from 140 to 160 units, 80 high.
  writer.Add(scene.flats, {
                              .text = "II",
                              .x = 90.0f,
                              .y = 50.0f,
                              .size = 50.0f,
                              .color = {.red = 1.0f},
                              .isSlanted = false,
                              .rim = RIM,
                          });
  // All edges lie under all letters: one never covers the letter before it.
  REQUIRE(scene.flats.size() == 4);
  CHECK(scene.flats.at(2).tint == ace::render::Color{.red = 1.0f});
  CHECK(scene.flats.at(3).tint == ace::render::Color{.red = 1.0f});
  CHECK(scene.flats.at(0).to.left <= scene.flats.at(2).to.left - RIM);
  CHECK(scene.flats.at(1).to.bottom >= scene.flats.at(3).to.bottom + RIM);

  const Picture picture = PictureRenderer(gpu.Get()).Draw(
      scene, static_cast<std::uint32_t>(640.0f * scale),
      static_cast<std::uint32_t>(480.0f * scale));
  const auto at = [&](float x, float y) {
    const auto pixel =
        picture.pixels.begin() +
        static_cast<std::ptrdiff_t>(
            (static_cast<std::size_t>(y * scale) * picture.width +
             static_cast<std::size_t>(x * scale)) *
            Picture::BYTES_PER_PIXEL);
    return std::array<int, 3>{*pixel, *(pixel + 1), *(pixel + 2)};
  };
  constexpr std::array GROUND{0, 255, 0};
  constexpr std::array LETTER{255, 0, 0};
  const auto isEdge = [](const std::array<int, 3>& color) {
    // It lets a little of the ground through.
    return color.at(0) == 0 && color.at(2) == 0 &&
           std::abs(color.at(1) -
                    std::lround(255.0f * (1.0f - ace::render::RIM_COVERS))) <=
               2;
  };
  for (const float bar : {100.0f, 140.0f}) {
    CAPTURE(bar);
    CHECK(at(bar + 0.5f, 90.0f) == LETTER);
    CHECK(at(bar + 19.5f, 90.0f) == LETTER);
    CHECK(isEdge(at(bar - 1.5f, 90.0f)));
    CHECK(isEdge(at(bar + 20.5f, 90.0f)));
    CHECK(isEdge(at(bar + 10.0f, 48.5f)));
    CHECK(isEdge(at(bar + 10.0f, 131.0f)));
    CHECK(at(bar - 3.5f, 90.0f) == GROUND);
    CHECK(at(bar + 23.0f, 90.0f) == GROUND);
    // Round at the corners: next to nothing where a square one would be.
    CHECK(at(bar - 2.0f + 0.1f, 48.1f).at(1) > 200);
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
