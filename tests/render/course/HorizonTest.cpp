#include "render/course/Horizon.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

using ace::assets::Picture;
using ace::render::Color;
using ace::render::HazySky;
using ace::render::HorizonOf;

namespace {

  constexpr std::size_t WIDTH = 4;
  constexpr std::size_t HEIGHT = 256;

  // As the game's: the bottom row first, whose lowest rows are black.
  Picture MadeSky() {
    Picture picture{.width = WIDTH, .height = HEIGHT};
    for (std::size_t y = 0; y < HEIGHT; ++y) {
      for (std::size_t x = 0; x < WIDTH; ++x) {
        std::array<std::uint8_t, 3> color{0, 0, 255};
        if (y < 9) {
          color = {0, 0, 0};
        } else if (y < 80) {
          color = {200, 100, 40};
        }
        picture.pixels.insert(picture.pixels.end(), color.begin(), color.end());
        picture.pixels.push_back(255);
      }
    }
    return picture;
  }

  // Red clouds up to the top, whose last rows fade into black, or else into
  // another red. As many times as large as the game's.
  Picture SkyThatEndsIn(int red, std::size_t times = 1, int clouds = 60) {
    constexpr int FADE = 230;
    constexpr int END = 250;
    Picture picture{.width = WIDTH, .height = times * HEIGHT};
    for (std::size_t y = 0; y < picture.height; ++y) {
      const int row = static_cast<int>(y / times);
      const int faded = std::clamp(row - FADE, 0, END - FADE);
      const auto value = static_cast<std::uint8_t>(
          clouds + (red - clouds) * faded / (END - FADE));
      for (std::size_t x = 0; x < WIDTH; ++x) {
        picture.pixels.insert(picture.pixels.end(), {value, 0, 0, 255});
      }
    }
    return picture;
  }

  int RedAt(const Picture& picture, std::size_t y) {
    return picture.pixels.at(y * picture.width * Picture::BYTES_PER_PIXEL);
  }

}  // namespace

TEST_CASE("the horizon has the color of the sky just over its black edge") {
  const Color horizon = HorizonOf(MadeSky());
  CHECK(std::abs(horizon.red * 255.0f - 200.0f) < 1.0f);
  CHECK(std::abs(horizon.green * 255.0f - 100.0f) < 1.0f);
  CHECK(std::abs(horizon.blue * 255.0f - 40.0f) < 1.0f);
}

TEST_CASE("the sky goes over into the horizon's color, without a black edge") {
  const Picture sky = MadeSky();
  const Picture hazy = HazySky(sky);
  REQUIRE(hazy.pixels.size() == sky.pixels.size());
  for (std::size_t y = 0; y < 80; ++y) {
    CHECK(std::abs(RedAt(hazy, y) - 200) <= 1);
  }
  // Higher up it is as it was.
  for (std::size_t y = 80; y < HEIGHT; ++y) {
    CHECK(RedAt(hazy, y) == RedAt(sky, y));
  }
}

TEST_CASE("a sky that ends in black is closed with its clouds' color") {
  const std::size_t times = GENERATE(1U, 4U);
  const Picture sky = SkyThatEndsIn(0, times);
  const Picture whole = HazySky(sky);
  REQUIRE(whole.pixels.size() == sky.pixels.size());
  // The sky's lid shows the row at 254: no black, and nowhere a step.
  CHECK(std::abs(RedAt(whole, 254 * times) - 60) <= 1);
  for (std::size_t y = 200 * times; y < whole.height; ++y) {
    CAPTURE(y);
    CHECK(RedAt(whole, y) >= 45);
    CHECK(std::abs(RedAt(whole, y) - RedAt(whole, y - 1)) <= 3);
  }
  // Below that its clouds are as they were.
  for (std::size_t y = 40 * times; y < 210 * times; ++y) {
    CHECK(RedAt(whole, y) == RedAt(sky, y));
  }
}

TEST_CASE("a sky that ends in a color, or is black up there, stays so") {
  const Picture sky =
      GENERATE(SkyThatEndsIn(250), SkyThatEndsIn(20), SkyThatEndsIn(0, 1, 0));
  const Picture whole = HazySky(sky);
  for (std::size_t y = 40; y < HEIGHT; ++y) {
    CHECK(RedAt(whole, y) == RedAt(sky, y));
  }
}

TEST_CASE("a large picture has a mean color too") {
  // So many pixels that a float can't count their sum in ones.
  constexpr std::size_t SIDE = 4096;
  Picture picture{.width = SIDE, .height = SIDE};
  picture.pixels.assign(SIDE * SIDE * Picture::BYTES_PER_PIXEL, 3);
  const Color mean = ace::render::ColorOfRows(picture, 0.0f, 1.0f);
  CHECK(std::abs(255.0f * mean.red - 3.0f) < 0.01f);
}

TEST_CASE("any picture can be a sky") {
  const Picture pixel{.width = 1, .height = 1, .pixels = {10, 20, 30, 255}};
  CHECK(HazySky(pixel) == pixel);
}
