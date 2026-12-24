#include "render/TestGpu.hpp"
#include "render/course/RoadSheet.hpp"
#include "render/gpu/Renderer.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <vector>

using ace::assets::Picture;
using ace::render::MoveToRoadSheet;
using ace::render::RoadSheet;
using ace::render::Vertex;

namespace {

  constexpr std::size_t SIDE = 64;

  // As the original's sheets: eight small surfaces over two large ones.
  // The colors come from each pixel's place.
  template <typename ColorOf>
  Picture MadeSheet(const ColorOf& colorOf, std::size_t side = SIDE) {
    Picture picture{.width = side, .height = side};
    for (std::size_t y = 0; y < side; ++y) {
      for (std::size_t x = 0; x < side; ++x) {
        const std::array<std::uint8_t, 3> color = colorOf(x, y);
        picture.pixels.insert(picture.pixels.end(), color.begin(), color.end());
        picture.pixels.push_back(255);
      }
    }
    return picture;
  }

  // As the graphics processor reads a texture: between the middles of its
  // pixels, repeated past its edges.
  float RedAt(const Picture& picture, const Vertex& corner) {
    const float x = corner.u * static_cast<float>(picture.width) - 0.5f;
    const float y = corner.v * static_cast<float>(picture.height) - 0.5f;
    const float left = std::floor(x);
    const float top = std::floor(y);
    const auto pixel = [&](float across, float down) {
      const auto wrapped = [](float place, std::size_t size) {
        const auto length = static_cast<int>(size);
        return static_cast<std::size_t>((static_cast<int>(place) + length) %
                                        length);
      };
      const std::size_t at = (wrapped(down, picture.height) * picture.width +
                              wrapped(across, picture.width)) *
                             Picture::BYTES_PER_PIXEL;
      return static_cast<float>(picture.pixels.at(at));
    };
    const float right = x - left;
    const float below = y - top;
    return (pixel(left, top) * (1.0f - right) +
            pixel(left + 1.0f, top) * right) *
               (1.0f - below) +
           (pixel(left, top + 1.0f) * (1.0f - right) +
            pixel(left + 1.0f, top + 1.0f) * right) *
               below;
  }

  // The road's sheet with one surface red and all others green.
  Picture SheetWithRed(bool isLarge) {
    return RoadSheet(MadeSheet([&](std::size_t x, std::size_t y) {
      const bool isRed = isLarge ? x < SIDE / 2 && y >= SIDE / 2
                                 : x / (SIDE / 4) == 2 && y / (SIDE / 4) == 1;
      return isRed ? std::array<std::uint8_t, 3>{255, 0, 0}
                   : std::array<std::uint8_t, 3>{0, 255, 0};
    }));
  }

  // A road of the red surface, ten rows long, that lies flat.
  std::vector<Vertex> RoadOfRed(bool isLarge) {
    constexpr float INSIDE = 0.0025f;
    const float left = isLarge ? 0.0f : 0.5f;
    const float top = isLarge ? 0.5f : 0.25f;
    const float size = isLarge ? 0.5f : 0.25f;
    std::vector<Vertex> corners;
    for (int row = 0; row < 10; ++row) {
      const auto corner = [&](bool far, bool right) {
        Vertex vertex{
            .position =
                {
                    .x = right ? 1.0f : -1.0f,
                    .z = static_cast<float>(row + (far ? 1 : 0)),
                },
            .u = right ? left + size - INSIDE : left + INSIDE,
            .v = far ? top + size - INSIDE : top + INSIDE,
        };
        MoveToRoadSheet(vertex);
        return vertex;
      };
      corners.insert(corners.end(), {
                                        corner(false, false),
                                        corner(true, false),
                                        corner(true, true),
                                        corner(false, false),
                                        corner(true, true),
                                        corner(false, true),
                                    });
    }
    return corners;
  }

}  // namespace

TEST_CASE("a surface looks the same on the road's own sheet") {
  const Picture original = MadeSheet([](std::size_t x, std::size_t y) {
    return std::array<std::uint8_t, 3>{
        static_cast<std::uint8_t>((x * 37 + y * 101) % 256),
    };
  });
  const Picture sheet = RoadSheet(original);
  // From just inside each surface's edges, as the road uses them.
  constexpr float INSIDE = 0.51f / static_cast<float>(SIDE);
  const auto check = [&](float left, float top, float size) {
    for (int step = 0; step <= 100; ++step) {
      const float part = static_cast<float>(step) / 100.0f;
      // Not in step with each other, so that all of it is seen.
      const float other = std::fmod(part * 7.3f, 1.0f);
      Vertex corner{
          .u = left + INSIDE + part * (size - 2.0f * INSIDE),
          .v = top + INSIDE + other * (size - 2.0f * INSIDE),
      };
      const float before = RedAt(original, corner);
      MoveToRoadSheet(corner);
      CHECK(std::abs(RedAt(sheet, corner) - before) < 0.1f);
    }
  };
  for (const float left : {0.0f, 0.25f, 0.5f, 0.75f}) {
    check(left, 0.0f, 0.25f);
    check(left, 0.25f, 0.25f);
  }
  check(0.0f, 0.5f, 0.5f);
  check(0.5f, 0.5f, 0.5f);
}

TEST_CASE("surfaces far away don't take their neighbours' colors") {
  const ace::tests::TestGpu gpu;
  ace::render::PictureRenderer renderer(gpu.Get());
  constexpr std::uint32_t SIZE = 64;
  const auto drawn = [&](bool isLarge, float distance) {
    const Picture sheet = SheetWithRed(isLarge);
    const std::vector<Vertex> corners = RoadOfRed(isLarge);
    const ace::render::Mesh mesh(gpu.Get(), corners);
    const ace::render::Texture texture(gpu.Get(), sheet,
                                       ace::render::Texture::Sizes::ALL);
    ace::render::Scene scene;
    scene.items.push_back({
        .mesh = &mesh,
        .texture = &texture,
        .placement = {.position = {.y = -2.0f, .z = distance}},
    });
    scene.camera.halfHeight = 0.2f;
    return renderer.Draw(scene, SIZE, SIZE);
  };
  for (const bool isLarge : {false, true}) {
    for (const float distance : {10.0f, 30.0f, 90.0f}) {
      const Picture picture = drawn(isLarge, distance);
      int mostGreen = 0;
      int mostRed = 0;
      for (std::size_t at = 0; at < picture.pixels.size();
           at += Picture::BYTES_PER_PIXEL) {
        mostRed = std::max(mostRed, int{picture.pixels.at(at)});
        mostGreen = std::max(mostGreen, int{picture.pixels.at(at + 1)});
      }
      CAPTURE(isLarge, distance);
      // The farthest road is lower than a pixel. At its edges a place just
      // outside may be read.
      CHECK(mostRed > 50);
      CHECK(mostGreen <= 4);
    }
  }
}

TEST_CASE("a road's sheet can be made from any picture") {
  CHECK(RoadSheet({.width = 1, .height = 1, .pixels = {1, 2, 3, 255}}).width ==
        40);
}

TEST_CASE("the green lamp of the sheet shines, and nothing else does") {
  // Bright green all over: only the fourth small surface is the lamp.
  const Picture green = MadeSheet([](std::size_t, std::size_t) {
    return std::array<std::uint8_t, 3>{40, 240, 40};
  });
  // The wall around a lamp is no greener than it is red.
  const Picture wall = MadeSheet([](std::size_t, std::size_t) {
    return std::array<std::uint8_t, 3>{90, 90, 60};
  });
  const auto shineAt = [](const Picture& sheet, std::size_t surface) {
    // In the middle of the surface, of which there are ten in the row.
    const std::size_t x = (2 * surface + 1) * sheet.width / 20;
    const std::size_t at =
        (sheet.height / 4 * sheet.width + x) * Picture::BYTES_PER_PIXEL;
    return static_cast<int>(sheet.pixels.at(at + 3));
  };
  for (std::size_t surface = 0; surface < 10; ++surface) {
    CAPTURE(surface);
    CHECK((shineAt(RoadSheet(green), surface) > 150) == (surface == 3));
    CHECK(shineAt(RoadSheet(wall), surface) == 0);
  }
}

TEST_CASE("an enlarged sheet has every surface and lamp where the other has") {
  // Each surface in a color of its own, bright green the lamp's.
  const auto colorAt = [](std::size_t times) {
    return [times](std::size_t x, std::size_t y) {
      const std::size_t part = times * SIDE / 4;
      const bool isLarge = y >= 2 * part;
      const std::size_t number =
          isLarge ? 8 + x / (2 * part) : y / part * 4 + x / part;
      return std::array<std::uint8_t, 3>{
          static_cast<std::uint8_t>(20 * number),
          static_cast<std::uint8_t>(number == 3 ? 240 : 0),
      };
    };
  };
  constexpr std::size_t TIMES = 4;
  const Picture sheet = RoadSheet(MadeSheet(colorAt(1)));
  const Picture enlarged = RoadSheet(MadeSheet(colorAt(TIMES), TIMES * SIDE));
  REQUIRE(enlarged.width == TIMES * sheet.width);
  REQUIRE(enlarged.height == TIMES * sheet.height);
  bool isSame = true;
  for (std::size_t y = 0; y < enlarged.height; ++y) {
    for (std::size_t x = 0; x < enlarged.width; ++x) {
      const auto pixel = [](const Picture& picture, std::size_t across,
                            std::size_t down) {
        const std::size_t at =
            (down * picture.width + across) * Picture::BYTES_PER_PIXEL;
        return std::pair(picture.pixels.at(at), picture.pixels.at(at + 3));
      };
      isSame =
          isSame && pixel(enlarged, x, y) == pixel(sheet, x / TIMES, y / TIMES);
    }
  }
  CHECK(isSame);
}
