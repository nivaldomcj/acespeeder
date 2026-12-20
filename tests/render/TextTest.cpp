#include "MadeFont.hpp"
#include "PlayerFiles.hpp"
#include "TestGpu.hpp"
#include "assets/DataError.hpp"
#include "assets/extractor/FontPackage.hpp"
#include "render/Text.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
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

  // A capture of the original, as a picture.
  Picture ReadCapture(const std::filesystem::path& path) {
    const auto release = [](SDL_Surface* surface) {
      SDL_DestroySurface(surface);
    };
    using Surface = std::unique_ptr<SDL_Surface, decltype(release)>;
    const Surface read(SDL_LoadPNG(path.string().c_str()), release);
    REQUIRE(read);
    const Surface plain(SDL_ConvertSurface(read.get(), SDL_PIXELFORMAT_RGBA32),
                        release);
    REQUIRE(plain);
    Picture picture{
        .width = static_cast<std::size_t>(plain->w),
        .height = static_cast<std::size_t>(plain->h),
    };
    for (int y = 0; y < plain->h; ++y) {
      for (int x = 0; x < plain->w; ++x) {
        std::array<std::uint8_t, 4> pixel{};
        REQUIRE(SDL_ReadSurfacePixel(plain.get(), x, y, &pixel.at(0),
                                     &pixel.at(1), &pixel.at(2), &pixel.at(3)));
        picture.pixels.insert(picture.pixels.end(), pixel.begin(), pixel.end());
      }
    }
    return picture;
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
  writer.SetScale(2.0f);
  const std::vector<FlatItem> sharp = add(Align::LEFT);
  CHECK(sharp.front().to.left == 209.5f);
  CHECK(sharp.front().from.right == 42.0f);
  CHECK(sharp.front().to.right == 209.5f + 21.0f);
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

// The course demo of the original on Windows XP, 640 by 480 in fullscreen.
TEST_CASE("the game's words stand where the original's do, as it draws them") {
  const TestGpu gpu;
  const Picture original = ReadCapture(
      ace::tests::LocalPath("captures/phase2/fullscreen-attract-software.png"));
  const ace::assets::extractor::FontPackage package(
      ace::tests::LocalFile("originals/arialb32.exe"));
  TextWriter writer(gpu.Get(), Font(package.ReadFont(), "AriBlk.TTF"));
  // Of the pixels that are blue in either picture, how many are in both.
  // Blue stands out from the grey ground behind the original's words.
  const auto alike = [&](const TextLine& line) {
    Scene scene;
    writer.Add(scene.flats, line);
    const Picture ours = PictureRenderer(gpu.Get()).Draw(scene, 640, 480);
    double both = 0.0;
    double either = 0.0;
    for (std::size_t y = 425; y < 466; ++y) {
      for (std::size_t x = 455; x < 625; ++x) {
        const std::size_t at = (y * 640 + x) * Picture::BYTES_PER_PIXEL;
        const bool theirs =
            original.pixels.at(at + 2) > original.pixels.at(at) + 89;
        const bool own = ours.pixels.at(at + 2) > 127;
        both += theirs && own ? 1.0 : 0.0;
        either += theirs || own ? 1.0 : 0.0;
      }
    }
    return both / either;
  };
  const TextLine line{
      .text = "Stage 2-1",
      .x = 610.0f,
      .y = 425.0f,
      .size = 20.0f,
      .color = {.red = 0.3f, .green = 0.3f, .blue = 1.0f},
      .align = Align::RIGHT,
  };
  // Windows moves the edges of its letters to whole pixels, ours stay.
  const double best = alike(line);
  CHECK(best > 0.8);
  // Anything else is farther off.
  TextLine other = line;
  other.x += 1.0f;
  CHECK(alike(other) < best);
  other.x -= 2.0f;
  CHECK(alike(other) < best);
  other = line;
  other.y += 1.0f;
  CHECK(alike(other) < best);
  other.y -= 2.0f;
  CHECK(alike(other) < best);
  other = line;
  other.isSlanted = false;
  CHECK(alike(other) < 0.6);
}
