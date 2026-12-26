// What rushes past the viewer is smeared (Scene::rush, Rush.frag.hlsl).
#include "render/TestGpu.hpp"
#include "render/gpu/Renderer.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

using ace::assets::Picture;
using ace::math::Vector3;
using ace::render::Blend;
using ace::render::Color;
using ace::render::FlatItem;
using ace::render::Look;
using ace::render::Mesh;
using ace::render::PictureRenderer;
using ace::render::Scene;
using ace::render::SceneItem;
using ace::render::Vertex;
using ace::render::WHITE;
using ace::tests::TestGpu;

namespace {

  constexpr std::uint32_t SIZE = 256;
  constexpr Color GREEN{.green = 1.0f};

  void AddPlate(std::vector<Vertex>& corners, float left, float right,
                const Color& color) {
    const auto corner = [&](float x, float y) {
      return Vertex{
          .position = {.x = x, .y = y},
          .normal = {.z = -1.0f},
          .color = color,
      };
    };
    for (const Vertex& vertex : {
             corner(left, -1.0f),
             corner(left, 1.0f),
             corner(right, 1.0f),
             corner(left, -1.0f),
             corner(right, 1.0f),
             corner(right, -1.0f),
         }) {
      corners.push_back(vertex);
    }
  }

  // Two units wide and high, facing a viewer at the origin: black and white
  // stripes from its foot to its top.
  std::vector<Vertex> Stripes() {
    constexpr int COUNT = 16;
    std::vector<Vertex> corners;
    for (int i = 0; i < COUNT; ++i) {
      const auto left = 2.0f * static_cast<float>(i) / COUNT - 1.0f;
      AddPlate(corners, left, left + 2.0f / COUNT,
               i % 2 == 0 ? Color{} : WHITE);
    }
    return corners;
  }

  std::vector<Vertex> Plate() {
    std::vector<Vertex> corners;
    AddPlate(corners, -1.0f, 1.0f, WHITE);
    return corners;
  }

  constexpr Look RUSHING{.rushesPast = true};
  constexpr Vector3 AHEAD{.z = 16.0f};

  struct Stage {
    TestGpu gpu;
    PictureRenderer renderer{gpu.Get()};
    Mesh stripes{gpu.Get(), Stripes()};
    Mesh plate{gpu.Get(), Plate()};
    // The stripes fill the picture at any distance.
    Scene scene{.camera = {.halfHeight = 0.5f}};

    void AddStripes(float distance, const Look& look = RUSHING) {
      scene.items.push_back({
          .mesh = &stripes,
          .placement =
              {
                  .position = {.z = distance},
                  .scale = {.x = 0.6f * distance, .y = 0.6f * distance},
              },
          .look = look,
      });
    }

    // A square of so many tenths of the picture's height.
    void AddSquare(float distance, const Look& look, float x = 0.0f) {
      constexpr float PART = 0.1f;
      scene.items.push_back({
          .mesh = &plate,
          .placement =
              {
                  .position = {.x = x * distance, .z = distance},
                  .scale = {.x = PART * distance, .y = PART * distance},
              },
          .look = look,
      });
    }

    Picture Draw(bool isRushing, std::uint32_t width = SIZE) {
      scene.rush = isRushing ? std::optional(AHEAD) : std::nullopt;
      return renderer.Draw(scene, width, SIZE);
    }
  };

  int RedAt(const Picture& picture, std::size_t x, std::size_t y) {
    return picture.pixels.at((y * picture.width + x) *
                             Picture::BYTES_PER_PIXEL);
  }

  // How many pixels of a row, from one to another, are neither black nor
  // white.
  int Smeared(const Picture& picture, std::size_t from, std::size_t to) {
    int count = 0;
    for (std::size_t x = from; x < to; ++x) {
      const int red = RedAt(picture, x, SIZE / 2);
      count += red > 30 && red < 225 ? 1 : 0;
    }
    return count;
  }

}  // namespace

TEST_CASE("what is near is smeared away from where the viewer goes") {
  Stage stage;
  // With and without smooth edges, each of which has its own way there.
  stage.renderer.Set({.samples = GENERATE(1, 2, 4)});
  stage.AddStripes(50.0f);
  const Picture still = stage.Draw(false);
  const Picture rushing = stage.Draw(true);
  CHECK(Smeared(still, 0, SIZE) < 30);
  // At the sides, and hardly in the middle.
  CHECK(Smeared(rushing, 0, 64) > 40);
  CHECK(Smeared(rushing, 192, SIZE) > 40);
  CHECK(Smeared(rushing, 118, 138) <= Smeared(still, 118, 138) + 4);
  // As bright as before, on the whole.
  const auto mean = [](const Picture& picture) {
    double sum = 0.0;
    for (std::size_t x = 0; x < SIZE; ++x) {
      sum += RedAt(picture, x, SIZE / 2);
    }
    return sum / SIZE;
  };
  CHECK(std::abs(mean(still) - mean(rushing)) < 12.0);
}

TEST_CASE("what is far away or goes along with the viewer stays sharp") {
  Stage stage;
  const bool isFar = GENERATE(true, false);
  if (isFar) {
    stage.AddStripes(4000.0f);
  } else {
    stage.AddStripes(50.0f, {});
  }
  CHECK(stage.Draw(true).pixels == stage.Draw(false).pixels);
}

TEST_CASE("a scene whose viewer stands has nothing to smear") {
  Stage stage;
  stage.AddStripes(50.0f);
  const Picture still = stage.Draw(false);
  stage.scene.rush = Vector3{};
  CHECK(stage.renderer.Draw(stage.scene, SIZE, SIZE).pixels == still.pixels);
}

TEST_CASE("a machine before the road is sharp and leaves no trace on it") {
  Stage stage;
  stage.AddStripes(50.0f);
  const Picture road = stage.Draw(true);
  // Green and to the right, where the road is smeared most.
  stage.AddSquare(40.0f, {.tint = GREEN}, 0.3f);
  const Picture both = stage.Draw(true);
  const auto isGreen = [&](std::size_t x) {
    const std::size_t at =
        (SIZE / 2 * both.width + x) * Picture::BYTES_PER_PIXEL;
    return both.pixels.at(at) == 0 && both.pixels.at(at + 1) == 255;
  };
  // From 0.2 to 0.4 of the picture's half to the right: 128 + 256 x that.
  for (std::size_t x = 181; x < 229; ++x) {
    CAPTURE(x);
    CHECK(isGreen(x));
  }
  for (const std::size_t x : {170U, 175U, 236U, 245U}) {
    CAPTURE(x);
    const std::size_t at =
        (SIZE / 2 * both.width + x) * Picture::BYTES_PER_PIXEL;
    // Grey, as the road is: at most a smooth edge's hint of green.
    CHECK(std::abs(both.pixels.at(at) - both.pixels.at(at + 1)) < 16);
  }
  CHECK(road.pixels != both.pixels);
}

TEST_CASE("light over the road stays sharp, like a flame's") {
  Stage stage;
  stage.AddStripes(50.0f, {.tint = {}, .rushesPast = true});
  // The stripes are the light: half as bright as they can be.
  constexpr Color HALF{.red = 0.5f, .green = 0.5f, .blue = 0.5f};
  stage.AddStripes(45.0f, {.blend = Blend::ADD, .tint = HALF});
  const Picture still = stage.Draw(false);
  const Picture rushing = stage.Draw(true);
  int brightest = 0;
  for (std::size_t x = 0; x < SIZE; ++x) {
    const int before = RedAt(still, x, SIZE / 2);
    brightest = std::max(brightest, before);
    if (before > 120) {
      CAPTURE(x);
      CHECK(std::abs(RedAt(rushing, x, SIZE / 2) - before) <= 2);
    }
  }
  CHECK(brightest > 120);
}

TEST_CASE("the words over a smeared picture are sharp") {
  Stage stage;
  stage.AddStripes(50.0f);
  const FlatItem word{
      .to = {.left = 100.0f, .top = 100.0f, .right = 200.0f, .bottom = 300.0f},
      .tint = GREEN,
  };
  const bool isOnTop = GENERATE(true, false);
  (isOnTop ? stage.scene.top : stage.scene.flats).push_back(word);
  const Picture still = stage.Draw(false);
  const Picture rushing = stage.Draw(true);
  int covered = 0;
  for (std::size_t x = 0; x < SIZE; ++x) {
    const std::size_t at =
        (SIZE / 2 * still.width + x) * Picture::BYTES_PER_PIXEL;
    const bool isWord =
        still.pixels.at(at) == 0 && still.pixels.at(at + 1) > 250;
    if (isWord) {
      ++covered;
      CHECK(rushing.pixels.at(at + 1) == still.pixels.at(at + 1));
      CHECK(rushing.pixels.at(at) == 0);
    }
  }
  CHECK(covered > 30);
}

TEST_CASE("a narrower picture is smeared alike, and not from beside it") {
  Stage stage;
  stage.AddStripes(50.0f);
  stage.scene.aspect = 1.0f;
  const Picture alone = stage.Draw(true);
  // The same in the middle of a window twice as wide.
  const Picture within = stage.Draw(true, 2 * SIZE);
  int largest = 0;
  for (std::size_t x = 0; x < SIZE; ++x) {
    CHECK(RedAt(within, x / 2, SIZE / 2) == 0);
    // Other places of the noise, so not to the bit.
    largest =
        std::max(largest, std::abs(RedAt(alone, x, SIZE / 2) -
                                   RedAt(within, SIZE / 2 + x, SIZE / 2)));
  }
  CHECK(largest < 60);
}

TEST_CASE("the black beside a picture isn't smeared into its edges") {
  Stage stage;
  stage.scene.items.push_back({
      .mesh = &stage.plate,
      .placement =
          {
              .position = {.z = 50.0f},
              .scale = {.x = 200.0f, .y = 200.0f},
          },
      .look = RUSHING,
  });
  // Black at its sides, or above and below it.
  const bool isBeside = GENERATE(true, false);
  stage.scene.aspect = isBeside ? 0.5f : 2.0f;
  const Picture picture = stage.Draw(true);
  int white = 0;
  for (std::size_t i = 0; i < SIZE; ++i) {
    const int red = isBeside ? RedAt(picture, i, 100) : RedAt(picture, 100, i);
    CAPTURE(i, red);
    CHECK((red == 0 || red == 255));
    white += red == 255 ? 1 : 0;
  }
  CHECK(white == SIZE / 2);
}

TEST_CASE("light that lies on the road is smeared with it") {
  Stage stage;
  stage.AddStripes(50.0f, {.tint = {}, .rushesPast = true});
  stage.AddStripes(49.0f, {.blend = Blend::ADD, .rushesPast = true});
  CHECK(Smeared(stage.Draw(false), 0, SIZE) < 30);
  const Picture rushing = stage.Draw(true);
  CHECK(Smeared(rushing, 0, 64) > 40);
  CHECK(Smeared(rushing, 192, SIZE) > 40);
}

TEST_CASE("nothing is smeared behind the doors") {
  Stage stage;
  stage.AddStripes(50.0f);
  stage.scene.front.push_back({
      .mesh = &stage.plate,
      .placement =
          {
              .position = {.y = 20.0f, .z = 45.0f},
              .scale = {.x = 40.0f, .y = 10.0f},
          },
  });
  CHECK(stage.Draw(true).pixels == stage.Draw(false).pixels);
}
