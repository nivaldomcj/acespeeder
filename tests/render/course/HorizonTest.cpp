#include "render/course/Horizon.hpp"

#include <catch2/catch_test_macros.hpp>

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

TEST_CASE("any picture can be a sky") {
  const Picture pixel{.width = 1, .height = 1, .pixels = {10, 20, 30, 255}};
  CHECK(HazySky(pixel) == pixel);
}
