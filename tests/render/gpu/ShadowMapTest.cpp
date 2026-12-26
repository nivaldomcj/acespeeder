#include "render/TestGpu.hpp"
#include "render/gpu/Renderer.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

using ace::assets::Picture;
using ace::math::Orientation;
using ace::math::Vector3;
using ace::render::Blend;
using ace::render::Color;
using ace::render::Look;
using ace::render::Mesh;
using ace::render::Mirror;
using ace::render::PictureRenderer;
using ace::render::Placement;
using ace::render::Scene;
using ace::render::Shading;
using ace::render::Texture;
using ace::render::ThrownShadows;
using ace::render::Vertex;
using ace::render::WHITE;
using ace::tests::TestGpu;

namespace {

  constexpr std::uint32_t SIZE = 200;

  // Lies flat, one unit to each side, and shows its upper side.
  std::vector<Vertex> Plate() {
    const auto corner = [](float x, float z) {
      return Vertex{
          .position = {.x = x, .z = z},
          .normal = {.y = 1.0f},
      };
    };
    return {
        corner(-1.0f, -1.0f), corner(-1.0f, 1.0f), corner(1.0f, 1.0f),
        corner(-1.0f, -1.0f), corner(1.0f, 1.0f),  corner(1.0f, -1.0f),
    };
  }

  Placement Wide(const Vector3& position, float size) {
    return {
        .position = position,
        .scale = {.x = size, .y = 1.0f, .z = size},
    };
  }

  // Looks straight down from so high, and there sees as far to each side as
  // half of that: x to the right and z to the top.
  ace::render::Camera Above(float height) {
    return {
        .position = {.y = height},
        .orientation =
            {
                .right = {.x = 1.0f},
                .up = {.z = 1.0f},
                .forward = {.y = -1.0f},
            },
        .halfHeight = 0.5f,
    };
  }

  // Half to the right and half down.
  Vector3 Slanting() {
    return Normalized(Vector3{.x = 1.0f, .y = -1.0f});
  }

  // Everything around a floor that takes shadows. Of a color nothing is left
  // in them but a fifth.
  struct Stage {
    TestGpu gpu;
    PictureRenderer renderer{gpu.Get()};
    Mesh plate{gpu.Get(), Plate()};
    Scene scene{.camera = Above(200.0f)};
    ThrownShadows shadows{
        .direction = Slanting(),
        .left = {.red = 0.2f, .green = 0.2f, .blue = 0.2f},
        .reach = 330.0f,
    };

    explicit Stage(const Look& floor = {.shadowed = 1.0f}) {
      scene.items.push_back(
          {.mesh = &plate, .placement = Wide({}, 400.0f), .look = floor});
    }

    void Throw(const Placement& placement) {
      shadows.casters.push_back({.mesh = &plate, .placement = placement});
    }

    // How bright the floor is, from 0 to 255, at a place of it.
    [[nodiscard]] int At(const Picture& picture, float x, float z) const {
      const float seen = scene.camera.halfHeight * scene.camera.position.y;
      const auto pixel = [seen](float place) {
        return static_cast<std::size_t>((place / seen + 1.0f) / 2.0f *
                                        static_cast<float>(SIZE));
      };
      return picture.pixels.at((pixel(-z) * SIZE + pixel(x)) *
                               Picture::BYTES_PER_PIXEL);
    }

    Picture Draw() {
      scene.shadows = shadows;
      return DrawWithout();
    }

    // As the scene is, without them.
    Picture DrawWithout() {
      return renderer.Draw(scene, SIZE, SIZE);
    }
  };

  constexpr int LEFT = 51;

  bool IsAbout(int value, int wanted) {
    return std::abs(value - wanted) <= 2;
  }

}  // namespace

TEST_CASE("a shadow lies where the light throws it, and nowhere else") {
  Stage stage;
  stage.Throw(Wide({.y = 30.0f}, 20.0f));
  const Picture picture = stage.Draw();
  // As far to the right as the plate is high.
  CHECK(IsAbout(stage.At(picture, 30.0f, 0.0f), LEFT));
  CHECK(IsAbout(stage.At(picture, 45.0f, 15.0f), LEFT));
  CHECK(IsAbout(stage.At(picture, 15.0f, -15.0f), LEFT));
  // The caster itself isn't in the scene, and below it there is light.
  for (const auto& [x, z] : std::vector<std::pair<float, float>>{
           {0.0f, 0.0f},
           {5.0f, 0.0f},
           {55.0f, 0.0f},
           {30.0f, 26.0f},
           {30.0f, -26.0f},
           {-60.0f, 60.0f},
           {90.0f, -90.0f},
       }) {
    CAPTURE(x, z);
    CHECK(stage.At(picture, x, z) == 255);
  }
}

TEST_CASE("a shadow has a soft edge without steps") {
  Stage stage;
  stage.Throw(Wide({.y = 30.0f}, 20.0f));
  const Picture picture = stage.Draw();
  int last = 255;
  int between = 0;
  for (int x = 3; x < 20; ++x) {
    const int here = stage.At(picture, static_cast<float>(x), 0.0f);
    CHECK(here <= last);
    between += here > LEFT + 3 && here < 252 ? 1 : 0;
    last = here;
  }
  CHECK(last < LEFT + 3);
  CHECK(between >= 2);
  CHECK(between <= 5);
}

TEST_CASE("a shadow's edge doesn't tremble as the viewer moves") {
  Stage stage;
  // As wide as the finest picture's pixels are half, and turned, so that its
  // edges lie on none of them.
  stage.scene.camera = Above(60.0f);
  Placement plate = Wide({.y = 30.0f}, 14.0f);
  plate.orientation = ace::math::AroundY(0.3f);
  stage.Throw(plate);
  // The viewer goes along the floor in steps of one of its own pixels: then
  // each picture has to be the last one, only as far to the side.
  const float pixel = 60.0f / static_cast<float>(SIZE);
  const Picture first = stage.Draw();
  int most = 0;
  for (int step = 1; step <= 4; ++step) {
    stage.scene.camera.position.x = static_cast<float>(step) * pixel;
    const Picture next = stage.Draw();
    const auto side = static_cast<std::size_t>(step);
    for (std::size_t y = 0; y < SIZE; ++y) {
      for (std::size_t x = 0; x + side < SIZE; ++x) {
        const auto at = [y](std::size_t column) {
          return (y * SIZE + column) * Picture::BYTES_PER_PIXEL;
        };
        most = std::max(most, std::abs(next.pixels.at(at(x)) -
                                       first.pixels.at(at(x + side))));
      }
    }
  }
  CHECK(most <= 3);
}

TEST_CASE("a surface takes as much of a shadow as it says") {
  Stage stage(
      {.tint = {.red = 0.8f, .green = 0.8f, .blue = 0.8f}, .shadowed = 0.5f});
  stage.Throw(Wide({.y = 30.0f}, 20.0f));
  const Picture picture = stage.Draw();
  CHECK(IsAbout(stage.At(picture, 30.0f, 0.0f), 122));
  CHECK(IsAbout(stage.At(picture, 0.0f, 0.0f), 204));

  // None at all, as all else in a scene.
  stage.scene.items.at(0).look.shadowed = 0.0f;
  CHECK(IsAbout(stage.At(stage.Draw(), 30.0f, 0.0f), 204));
}

TEST_CASE("without casters nothing is darker, to the last bit") {
  Stage stage;
  const Picture without = stage.Draw();
  stage.scene.shadows.reset();
  CHECK(stage.DrawWithout().pixels == without.pixels);
  CHECK(stage.At(without, 30.0f, 0.0f) == 255);
}

TEST_CASE("a surface doesn't darken itself, however it leans") {
  // Towards the light and away from it, almost until none falls on it.
  const float angle = GENERATE(-0.7f, -0.3f, 0.0f, 0.3f, 0.5f, 0.7f);
  CAPTURE(angle);
  Stage stage;
  Placement& floor = stage.scene.items.at(0).placement;
  floor.orientation = ace::math::AroundZ(angle);
  stage.Throw(floor);
  const Picture picture = stage.Draw();
  int darkest = 255;
  for (std::size_t i = 0; i < picture.pixels.size();
       i += Picture::BYTES_PER_PIXEL) {
    darkest = std::min<int>(darkest, picture.pixels.at(i));
  }
  CHECK(darkest == 255);
}

TEST_CASE("what is turned away from the light has none to lose") {
  Stage stage;
  // The light comes from below: it falls on the floor's other side.
  stage.shadows.direction = Normalized(Vector3{.x = 1.0f, .y = 1.0f});
  stage.Throw(Wide({.y = -30.0f}, 200.0f));
  CHECK(stage.At(stage.Draw(), 30.0f, 0.0f) == 255);
}

TEST_CASE("a caster behind a surface throws nothing on it") {
  Stage stage;
  stage.Throw(Wide({.y = -30.0f}, 20.0f));
  const Picture picture = stage.Draw();
  CHECK(stage.At(picture, 30.0f, 0.0f) == 255);
  CHECK(stage.At(picture, -30.0f, 0.0f) == 255);
}

TEST_CASE("a shadow goes as far behind its caster as that says") {
  Stage stage;
  stage.Throw(Wide({.y = 30.0f}, 20.0f));
  float& reach = stage.shadows.casters.at(0).reach;
  // To the floor it is as far as a square's diagonal.
  reach = 60.0f;
  CHECK(IsAbout(stage.At(stage.Draw(), 30.0f, 0.0f), LEFT));
  reach = 30.0f;
  CHECK(stage.At(stage.Draw(), 30.0f, 0.0f) == 255);
  // Another that goes farther has its own.
  stage.Throw(Wide({.x = -60.0f, .y = 30.0f}, 20.0f));
  CHECK(IsAbout(stage.At(stage.Draw(), -30.0f, 0.0f), LEFT));
}

TEST_CASE("shadows can come and go from picture to picture") {
  Stage stage;
  const Picture none = stage.DrawWithout();
  stage.Throw(Wide({.y = 30.0f}, 20.0f));
  CHECK(IsAbout(stage.At(stage.Draw(), 30.0f, 0.0f), LEFT));
  stage.scene.shadows.reset();
  CHECK(stage.DrawWithout().pixels == none.pixels);
  // Again, with other samples a pixel and other pictures.
  stage.renderer.Set({.samples = 1});
  CHECK(IsAbout(stage.At(stage.Draw(), 30.0f, 0.0f), LEFT));
  stage.shadows.pixels = 512;
  CHECK(IsAbout(stage.At(stage.Draw(), 30.0f, 0.0f), LEFT));
}

TEST_CASE("shadows can be made ready before there are any") {
  Stage stage;
  ace::render::Renderer renderer(stage.gpu.Get(),
                                 SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
  CHECK(renderer.ReadyShadows());
  // Also after a change of the samples, which makes all of it anew.
  renderer.Set({.samples = 1});
  CHECK(renderer.ReadyShadows());
}

TEST_CASE("shadows end where they no longer reach") {
  const auto [reach, isThere] = GENERATE(table<float, bool>({
      {330.0f, false},
      {1650.0f, true},
      {12'000.0f, true},
  }));
  CAPTURE(reach);
  Stage stage;
  // From so high only the wider pictures see the floor.
  stage.scene.camera = Above(1800.0f);
  stage.scene.items.at(0).placement = Wide({}, 4000.0f);
  stage.shadows.reach = reach;
  stage.Throw(Wide({.y = 300.0f}, 200.0f));
  const Picture picture = stage.Draw();
  CHECK(IsAbout(stage.At(picture, 300.0f, 0.0f), isThere ? LEFT : 255));
  CHECK(stage.At(picture, -300.0f, 0.0f) == 255);
}

TEST_CASE("a shadow is the same whichever of the pictures shows it") {
  Stage stage;
  stage.scene.camera = Above(1500.0f);
  stage.scene.items.at(0).placement = Wide({}, 4000.0f);
  stage.shadows.reach = 12'000.0f;
  stage.Throw(Wide({.y = 300.0f}, 300.0f));
  const Picture picture = stage.Draw();
  // From the middle, where one picture is the finest, to where the next one
  // takes over.
  for (int x = 60; x < 540; x += 20) {
    CAPTURE(x);
    CHECK(IsAbout(stage.At(picture, static_cast<float>(x), 0.0f), LEFT));
  }
}

TEST_CASE("a light that shines straight down throws shadows too") {
  Stage stage;
  stage.shadows.direction = {.y = -1.0f};
  stage.Throw(Wide({.y = 30.0f}, 20.0f));
  const Picture picture = stage.Draw();
  CHECK(IsAbout(stage.At(picture, 0.0f, 0.0f), LEFT));
  CHECK(stage.At(picture, 40.0f, 0.0f) == 255);
}

TEST_CASE("shadows fall on lit meshes, and on those that mirror") {
  const bool isMirror = GENERATE(false, true);
  CAPTURE(isMirror);
  Look look{.shading = Shading::SMOOTH, .shadowed = 1.0f};
  look.gloss.specular = WHITE;
  if (isMirror) {
    look.mirror = Mirror{.power = 1.0f};
  }
  Stage stage(look);
  const Texture around(stage.gpu.Get(),
                       {.width = 1, .height = 1, .pixels = {0, 0, 0, 255}});
  stage.scene.surroundings = &around;
  // Half without a direction, and the light's spot over all of it.
  stage.scene.light = {
      .color = {.red = 0.3f, .green = 0.3f, .blue = 0.3f},
      .direction = Slanting(),
  };
  const Picture lit = stage.Draw();
  stage.Throw(Wide({.y = 30.0f}, 20.0f));
  const Picture picture = stage.Draw();
  CHECK(stage.At(picture, -60.0f, 60.0f) == stage.At(lit, -60.0f, 60.0f));
  // A fifth of the color, and nothing of the spot.
  const float falling = 0.5f + 0.3f * std::sqrt(0.5f);
  CHECK(IsAbout(stage.At(picture, 30.0f, 0.0f),
                static_cast<int>(255.0f * 0.2f * falling)));
  CHECK(stage.At(lit, 30.0f, 0.0f) > 150);
}

TEST_CASE("a point light still shines in a shadow") {
  Look look{.catchesLight = true, .shadowed = 1.0f};
  look.tint = {.red = 0.5f, .green = 0.5f, .blue = 0.5f};
  Stage stage(look);
  stage.Throw(Wide({.y = 30.0f}, 20.0f));
  const int dark = stage.At(stage.Draw(), 30.0f, 0.0f);
  stage.scene.pointLight = {
      .position = {.x = 30.0f, .y = 10.0f},
      .color = {.red = 0.5f},
      .reach = 100.0f,
  };
  CHECK(stage.At(stage.Draw(), 30.0f, 0.0f) > dark + 40);
}
