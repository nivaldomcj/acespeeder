#include "render/TestGpu.hpp"
#include "render/gpu/Renderer.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <numbers>
#include <utility>
#include <vector>

using ace::assets::Picture;
using ace::math::Vector3;
using ace::render::Blend;
using ace::render::Color;
using ace::render::Fog;
using ace::render::Light;
using ace::render::Look;
using ace::render::Mesh;
using ace::render::Mirror;
using ace::render::PictureRenderer;
using ace::render::Scene;
using ace::render::SceneItem;
using ace::render::Shading;
using ace::render::Texture;
using Sizes = ace::render::Texture::Sizes;
using ace::render::Vertex;
using ace::tests::TestGpu;

namespace {

  constexpr std::uint32_t SIZE = 64;
  constexpr Color ORANGE{.red = 0.8f, .green = 0.4f, .blue = 0.2f};

  // A square two units wide that faces a camera at the origin. The normals
  // of its left and right edges can differ.
  std::vector<Vertex> Square(const Color& color,
                             const Vector3& left = {.z = -1.0f},
                             const Vector3& right = {.z = -1.0f}) {
    const auto corner = [&](float x, float y) {
      return Vertex{
          .position = {.x = x, .y = y},
          .normal = x < 0.0f ? left : right,
          .u = (x + 1.0f) / 2.0f,
          .v = (1.0f - y) / 2.0f,
          .color = color,
      };
    };
    return {
        corner(-1.0f, -1.0f), corner(-1.0f, 1.0f), corner(1.0f, 1.0f),
        corner(-1.0f, -1.0f), corner(1.0f, 1.0f),  corner(1.0f, -1.0f),
    };
  }

  // At distance 10 the square fills the middle half of the picture, from
  // pixel 16 to pixel 48.
  Scene SceneOf(const std::vector<SceneItem>& items) {
    Scene scene{.hasGlow = true, .items = items};
    scene.camera.halfHeight = 0.2f;
    return scene;
  }

  SceneItem At(const Mesh& mesh, float distance, const Look& look = {}) {
    return {
        .mesh = &mesh,
        .placement = {.position = {.z = distance}},
        .look = look,
    };
  }

  // The color of one pixel, each part from 0 to 255.
  std::array<int, 3> PixelAt(const Picture& picture, std::size_t x,
                             std::size_t y) {
    const std::size_t at = (y * picture.width + x) * Picture::BYTES_PER_PIXEL;
    return {
        picture.pixels.at(at),
        picture.pixels.at(at + 1),
        picture.pixels.at(at + 2),
    };
  }

  bool Near(const std::array<int, 3>& pixel, const Color& color,
            float tolerance = 1.5f) {
    const std::array<float, 3> wanted{color.red, color.green, color.blue};
    for (std::size_t i = 0; i < pixel.size(); ++i) {
      const float difference =
          static_cast<float>(pixel.at(i)) - 255.0f * wanted.at(i);
      if (difference < -tolerance || difference > tolerance) {
        return false;
      }
    }
    return true;
  }

  // Black and white pixels that take turns.
  Picture Checkers(std::size_t size) {
    Picture picture{.width = size, .height = size};
    for (std::size_t y = 0; y < size; ++y) {
      for (std::size_t x = 0; x < size; ++x) {
        const std::uint8_t value = (x + y) % 2 == 0 ? 0 : 255;
        picture.pixels.insert(picture.pixels.end(), {value, value, value, 255});
      }
    }
    return picture;
  }

  // The square's color when lit in this way.
  std::array<int, 3> LitColor(PictureRenderer& renderer, const Mesh& mesh,
                              const Look& look, const Vector3& direction,
                              std::size_t x = 32, std::size_t y = 40) {
    Scene scene = SceneOf({At(mesh, 10.0f, look)});
    scene.light.direction = direction;
    return PixelAt(renderer.Draw(scene, SIZE, SIZE), x, y);
  }

}  // namespace

TEST_CASE("a textured square is drawn where it belongs") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ace::render::WHITE));
  // Red and green above blue and white.
  const Texture texture(gpu.Get(), {
                                       .width = 2,
                                       .height = 2,
                                       .pixels =
                                           {
                                               255,
                                               0,
                                               0,
                                               255,
                                               0,
                                               255,
                                               0,
                                               255,  //
                                               0,
                                               0,
                                               255,
                                               255,
                                               255,
                                               255,
                                               255,
                                               255,
                                           },
                                   });
  SceneItem item = At(mesh, 10.0f);
  item.texture = &texture;
  Scene scene = SceneOf({item});
  scene.background = ORANGE;
  const Picture picture = renderer.Draw(scene, SIZE, SIZE);

  REQUIRE(picture.width == SIZE);
  REQUIRE(picture.pixels.size() == std::size_t{4} * SIZE * SIZE);
  // The texture's pixels blend into each other, a little even here.
  CHECK(Near(PixelAt(picture, 24, 24), {.red = 1.0f}, 16.0f));
  CHECK(Near(PixelAt(picture, 40, 24), {.green = 1.0f}, 16.0f));
  CHECK(Near(PixelAt(picture, 24, 40), {.blue = 1.0f}, 16.0f));
  CHECK(Near(PixelAt(picture, 40, 40), ace::render::WHITE, 16.0f));
  // Just inside and just outside its edges.
  for (const std::size_t near : {std::size_t{15}, std::size_t{48}}) {
    CHECK(Near(PixelAt(picture, near, 32), ORANGE));
    CHECK(Near(PixelAt(picture, 32, near), ORANGE));
  }
  CHECK_FALSE(Near(PixelAt(picture, 16, 24), ORANGE));
  CHECK_FALSE(Near(PixelAt(picture, 47, 24), ORANGE));
}

TEST_CASE("what is nearer hides what is farther, in any order") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh red(gpu.Get(), Square({.red = 1.0f}));
  const Mesh green(gpu.Get(), Square({.green = 1.0f}));
  for (const bool nearFirst : {true, false}) {
    const SceneItem near = At(red, 10.0f);
    const SceneItem far = At(green, 11.0f);
    const Scene scene =
        SceneOf(nearFirst ? std::vector{near, far} : std::vector{far, near});
    CHECK(
        Near(PixelAt(renderer.Draw(scene, SIZE, SIZE), 32, 32), {.red = 1.0f}));
  }
}

TEST_CASE("what is nearer also hides what is farther very far away") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh red(gpu.Get(), Square({.red = 1.0f}));
  const Mesh green(gpu.Get(), Square({.green = 1.0f}));
  const auto at = [&](const Mesh& mesh, float distance) {
    SceneItem item = At(mesh, distance);
    item.placement.scale = {.x = 9'000.0f, .y = 9'000.0f, .z = 1.0f};
    return item;
  };
  for (const float distance : {8'000.0f, 30'000.0f, 60'000.0f}) {
    CAPTURE(distance);
    // As far apart as a pad and the road under it.
    const SceneItem near = at(red, distance);
    const SceneItem far = at(green, distance + 5.0f);
    for (const std::vector<SceneItem>& items :
         {std::vector{near, far}, std::vector{far, near}}) {
      Scene scene = SceneOf(items);
      scene.camera.far = 80'000.0f;
      CHECK(Near(PixelAt(renderer.Draw(scene, SIZE, SIZE), 32, 32),
                 {.red = 1.0f}));
    }
  }
}

TEST_CASE("only the front of a triangle shows, between near and far") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  const auto shows = [&](const SceneItem& item) {
    const Picture picture = renderer.Draw(SceneOf({item}), SIZE, SIZE);
    return Near(PixelAt(picture, 32, 32), ORANGE);
  };
  CHECK(shows(At(mesh, 10.0f)));
  SceneItem turned = At(mesh, 10.0f);
  turned.placement.orientation = ace::math::AroundY(std::numbers::pi_v<float>);
  CHECK_FALSE(shows(turned));
  CHECK_FALSE(shows(At(mesh, 0.9f)));
  CHECK(shows(At(mesh, 1.1f)));
  CHECK_FALSE(shows(At(mesh, -10.0f)));
  SceneItem large = At(mesh, 19'000.0f);
  large.placement.scale = {.x = 9'000.0f, .y = 9'000.0f, .z = 1.0f};
  CHECK(shows(large));
  large.placement.position.z = 21'000.0f;
  CHECK_FALSE(shows(large));
}

TEST_CASE("the camera's place and direction decide what it sees") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  SceneItem item = At(mesh, 0.0f);
  item.placement.position = {.x = 5.0f, .y = 3.0f, .z = 7.0f};
  item.placement.orientation = ace::math::AroundY(1.0f);
  Scene scene = SceneOf({item});
  // 10 units in front of the square's face.
  scene.camera.orientation = ace::math::AroundY(1.0f);
  scene.camera.position =
      item.placement.position - 10.0f * scene.camera.orientation.forward;
  const Picture picture = renderer.Draw(scene, 2 * SIZE, SIZE);
  // Twice as wide a picture shows more at its sides, at the same size.
  CHECK(Near(PixelAt(picture, 64, 32), ORANGE));
  CHECK(Near(PixelAt(picture, 49, 17), ORANGE));
  CHECK(Near(PixelAt(picture, 78, 46), ORANGE));
  CHECK(Near(PixelAt(picture, 46, 32), {}));
  CHECK(Near(PixelAt(picture, 81, 32), {}));
}

TEST_CASE("light falls on a mesh in the way it asks for") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  const Vector3 fromViewer{.z = 1.0f};
  const Vector3 fromBehind{.z = -1.0f};

  // Both lights are half as bright as white.
  const Color half{.red = 0.4f, .green = 0.2f, .blue = 0.1f};
  for (const Shading shading : {Shading::FLAT, Shading::SMOOTH}) {
    const Look look{.shading = shading};
    CHECK(Near(LitColor(renderer, mesh, look, fromViewer), ORANGE));
    CHECK(Near(LitColor(renderer, mesh, look, fromBehind), half));
    // At 60 degrees, half the light arrives: 0.5 + 0.5 x 0.5.
    CHECK(Near(LitColor(renderer, mesh, look, {.x = 0.8660254f, .z = 0.5f}),
               {.red = 0.6f, .green = 0.3f, .blue = 0.15f}));
  }
  CHECK(Near(LitColor(renderer, mesh, {}, fromBehind), ORANGE));

  const Look glowing{
      .shading = Shading::SMOOTH,
      .gloss = {.emissive = {.red = 0.25f, .green = 0.25f, .blue = 0.25f}},
  };
  CHECK(Near(LitColor(renderer, mesh, glowing, fromBehind),
             {.red = 0.65f, .green = 0.45f, .blue = 0.35f}));
}

TEST_CASE("a light can differ from above, from around and from below") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  // Red from above, green from around, blue from below; nothing one way.
  constexpr Light SIDES{
      .above = {.red = 0.8f},
      .around = {.green = 0.6f},
      .below = {.blue = 0.4f},
      .color = {},
  };
  // The square faces the camera whichever way its normals point.
  const auto colorOf = [&](const Vector3& normal, const Look& look) {
    const Mesh mesh(gpu.Get(), Square(ace::render::WHITE, normal, normal));
    Scene scene = SceneOf({At(mesh, 10.0f, look)});
    (look.isUnderSky ? scene.skyLight : scene.light) = SIDES;
    return PixelAt(renderer.Draw(scene, SIZE, SIZE), 32, 40);
  };
  const Look look =
      GENERATE(Look{.shading = Shading::SMOOTH}, Look{.shading = Shading::FLAT},
               Look{.isUnderSky = true});
  CHECK(Near(colorOf({.y = 1.0f}, look), SIDES.above));
  CHECK(Near(colorOf({.z = -1.0f}, look), SIDES.around));
  CHECK(Near(colorOf({.y = -1.0f}, look), SIDES.below));
  // As much of the one as it looks up, and the rest of the other.
  CHECK(Near(colorOf({.x = 0.8f, .y = 0.6f}, look),
             {.red = 0.48f, .green = 0.24f}));
}

TEST_CASE("the sky's light falls on what is unlit, but under the sky") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  constexpr Look UNDER{.isUnderSky = true};
  const auto draw = [&](const Look& look, const Light& skyLight) {
    Scene scene = SceneOf({At(mesh, 10.0f, look)});
    scene.skyLight = skyLight;
    return renderer.Draw(scene, SIZE, SIZE);
  };
  constexpr Color DIM{.red = 0.25f, .green = 0.5f, .blue = 1.0f};
  constexpr Light FROM_VIEWER{.around = DIM, .color = {.red = 0.5f}};
  // 0.25 + 0.5 of the red, 0.5 of the green, all of the blue.
  CHECK(Near(PixelAt(draw(UNDER, FROM_VIEWER), 32, 40),
             {.red = 0.6f, .green = 0.2f, .blue = 0.2f}));
  constexpr Light FROM_BEHIND{
      .around = DIM,
      .color = {.red = 0.5f},
      .direction = {.z = -1.0f},
  };
  CHECK(Near(PixelAt(draw(UNDER, FROM_BEHIND), 32, 40),
             {.red = 0.2f, .green = 0.2f, .blue = 0.2f}));
  // Not on anything else, and as long as there is none all is as it was.
  const Picture plain = renderer.Draw(SceneOf({At(mesh, 10.0f)}), SIZE, SIZE);
  CHECK(draw({}, FROM_VIEWER).pixels == plain.pixels);
  CHECK(draw(UNDER, Scene{}.skyLight).pixels == plain.pixels);
}

TEST_CASE("what stands in front can have a light of its own") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ace::render::WHITE));
  constexpr Look LIT{.shading = Shading::FLAT};
  // The one in front only covers the left half.
  Scene scene = SceneOf({At(mesh, 10.0f, LIT)});
  scene.front = {At(mesh, 5.0f, LIT)};
  scene.front.front().placement.position.x = -1.0f;
  scene.light = {.around = {.red = 0.8f}, .color = {}};
  const auto draw = [&] {
    const Picture picture = renderer.Draw(scene, SIZE, SIZE);
    return std::pair(PixelAt(picture, 20, 32), PixelAt(picture, 40, 32));
  };
  // As long as it has none, it is lit as the rest.
  CHECK(Near(draw().first, {.red = 0.8f}));
  CHECK(Near(draw().second, {.red = 0.8f}));
  scene.frontLight = Light{.around = {.blue = 0.6f}, .color = {}};
  CHECK(Near(draw().first, {.blue = 0.6f}));
  CHECK(Near(draw().second, {.red = 0.8f}));
}

TEST_CASE("a stretched mesh is lit as it stands, not as it was made") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  // A roof that rises 45 degrees; four times as high it is almost a wall.
  constexpr float HALF = 0.70710678f;
  const Vector3 roof{.x = HALF, .y = HALF};
  const Mesh mesh(gpu.Get(), Square(ace::render::WHITE, roof, roof));
  Scene scene = SceneOf({At(mesh, 10.0f, {.isUnderSky = true})});
  scene.items.front().placement.scale.y = 4.0f;
  scene.skyLight = {.above = {.red = 1.0f}, .around = {}, .color = {}};
  // It looks up by 1 for 4 to the side: 1 / sqrt(17).
  CHECK(Near(PixelAt(renderer.Draw(scene, SIZE, SIZE), 32, 40),
             {.red = 0.2425f}));
}

TEST_CASE("flat triangles have one color, smooth ones blend") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  // The light reaches the left edge and not the right one.
  const Mesh mesh(gpu.Get(),
                  Square(ace::render::WHITE, {.z = -1.0f}, {.z = 1.0f}));
  const auto at = [&](Shading shading, std::size_t x) {
    return LitColor(renderer, mesh, {.shading = shading}, {.z = 1.0f}, x).at(0);
  };
  // Both triangles start at a left corner.
  CHECK(at(Shading::FLAT, 17) == 255);
  CHECK(at(Shading::FLAT, 46) == 255);
  // From 1 on the left to 0.5 on the right.
  CHECK(std::abs(at(Shading::SMOOTH, 17) - 249) <= 4);
  CHECK(std::abs(at(Shading::SMOOTH, 32) - 189) <= 4);
  CHECK(std::abs(at(Shading::SMOOTH, 46) - 133) <= 4);
}

TEST_CASE("a glossy mesh mirrors the light over its texture") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  const Look glossy{
      .shading = Shading::FLAT,
      .gloss = {.power = 50.0f, .specular = {.blue = 1.2f}},
  };
  const auto highlight = [&](const Vector3& direction) {
    return LitColor(renderer, mesh, glossy, direction).at(2);
  };
  // Straight on, the corner that colors the triangle mirrors 88 % of it
  // (it is 4 degrees off): 0.2 + 0.5 x 1.2 x 0.88.
  CHECK(std::abs(highlight({.z = 1.0f}) - 186) <= 2);
  // Off to the side nothing is mirrored: 0.2 x 0.75.
  CHECK(std::abs(highlight({.x = 0.8660254f, .z = 0.5f}) - 38) <= 2);
}

namespace {

  // What is around, as MirroredSky makes it: red where x is, blue on the other
  // side.
  Picture RedAndBlue() {
    Picture picture{.width = SIZE, .height = SIZE};
    for (std::size_t i = 0; i < std::size_t{SIZE} * SIZE; ++i) {
      const bool isRed = i % SIZE >= SIZE / 2;
      const std::uint8_t red = isRed ? 200 : 0;
      const std::uint8_t blue = isRed ? 0 : 200;
      picture.pixels.insert(picture.pixels.end(), {red, 0, blue, 255});
    }
    return picture;
  }

  Picture EvenPicture(std::uint8_t value) {
    return {.width = 1, .height = 1, .pixels = {value, value, value, 255}};
  }

  // Mirrors everything, but no light.
  Look MirrorLook(const Mirror& mirror = {.before = 1.0f, .along = 1.0f}) {
    return {.shading = Shading::SMOOTH, .mirror = mirror};
  }

  // The middle of the picture, with the square turned about an axis that goes
  // through its middle.
  std::array<int, 3> Mirrored(PictureRenderer& renderer, const Mesh& mesh,
                              const Texture* surroundings, const Look& look,
                              const ace::math::Orientation& turn = {}) {
    Scene scene = SceneOf({At(mesh, 10.0f, look)});
    scene.items.front().placement.orientation = turn;
    scene.surroundings = surroundings;
    return PixelAt(renderer.Draw(scene, SIZE, SIZE), 32, 32);
  }

}  // namespace

TEST_CASE("a mesh mirrors what is on the side it looks to") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh black(gpu.Get(), Square({}));
  const Texture around(gpu.Get(), RedAndBlue(), Sizes::ALL);
  const auto turned = [&](float angle) {
    return Mirrored(renderer, black, &around, MirrorLook(),
                    ace::math::AroundY(angle));
  };
  // It looks at the camera, along -z. Turned a little it mirrors one side,
  // and turned the other way the other.
  CHECK(Near(turned(-0.5f), {.red = 200.0f / 255.0f}));
  CHECK(Near(turned(0.5f), {.blue = 200.0f / 255.0f}));
}

TEST_CASE("only a mesh that mirrors does, and only where something is around") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  const Texture around(gpu.Get(), RedAndBlue());
  const auto draw = [&](const Look& look, const Texture* surroundings) {
    Scene scene = SceneOf({At(mesh, 10.0f, look)});
    scene.surroundings = surroundings;
    return renderer.Draw(scene, SIZE, SIZE).pixels;
  };
  for (const Shading shading :
       {Shading::UNLIT, Shading::FLAT, Shading::SMOOTH}) {
    const Look usual{
        .shading = shading,
        .gloss = {.power = 7.5f, .specular = {.red = 0.5f}},
    };
    Look mirrors = usual;
    mirrors.mirror = {.before = 0.5f, .along = 1.0f, .power = 20.0f};
    const auto pixels = draw(usual, nullptr);
    CHECK(draw(usual, &around) == pixels);
    CHECK(draw(mirrors, nullptr) == pixels);
    CHECK((draw(mirrors, &around) != pixels) == (shading != Shading::UNLIT));
  }
}

TEST_CASE("a mirror only makes lighter, and more along it than before it") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  const Mesh black(gpu.Get(), Square({}));
  const Texture night(gpu.Get(), EvenPicture(0));
  const Texture day(gpu.Get(), EvenPicture(255));
  constexpr Mirror PAINT{.before = 0.25f, .along = 0.75f};
  Look usual = MirrorLook(PAINT);
  usual.mirror.reset();
  // Under a black sky the paint stays as it is.
  CHECK(Mirrored(renderer, mesh, &night, MirrorLook(PAINT)) ==
        Mirrored(renderer, mesh, nullptr, usual));
  // From straight before it.
  const auto at = [&](float angle) {
    return Mirrored(renderer, black, &day, MirrorLook(PAINT),
                    ace::math::AroundY(angle))
        .at(0);
  };
  CHECK(std::abs(at(0.0f) - 64) <= 2);
  // At 60 degrees an eighth of the way to what it is from along it.
  CHECK(std::abs(at(std::numbers::pi_v<float> / 3.0f) - 80) <= 3);
  CHECK(at(1.4f) > 130);
}

TEST_CASE("a mirror that looks at the ground doesn't show the sky") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh black(gpu.Get(), Square({}));
  // White above and red below, to the rim.
  Picture round{.width = SIZE, .height = SIZE};
  for (std::size_t i = 0; i < std::size_t{SIZE} * SIZE; ++i) {
    // From -1 to 1, in the middle of a pixel.
    const auto from = [](std::size_t pixel) {
      return (static_cast<float>(pixel) + 0.5f) / (0.5f * SIZE) - 1.0f;
    };
    const float x = from(i % SIZE);
    const float z = from(i / SIZE);
    const std::uint8_t sky = x * x + z * z < 0.5f ? 255 : 0;
    round.pixels.insert(round.pixels.end(), {255, sky, sky, 255});
  }
  const Texture around(gpu.Get(), round, Sizes::ALL);
  // Leans so that one sees straight down in its middle, and straight up.
  constexpr float LEANING = std::numbers::pi_v<float> / 4.0f;
  const auto draw = [&](float angle) {
    Scene scene = SceneOf({At(black, 10.0f, MirrorLook())});
    scene.items.front().placement.orientation = ace::math::AroundX(angle);
    scene.surroundings = &around;
    return renderer.Draw(scene, SIZE, SIZE);
  };
  const Picture one = draw(LEANING);
  const Picture other = draw(-LEANING);
  const bool isDown = PixelAt(one, 20, 32).at(1) == 0;
  const Picture& down = isDown ? one : other;
  const Picture& up = isDown ? other : one;
  for (std::size_t y = 24; y < 40; ++y) {
    for (std::size_t x = 18; x < 46; ++x) {
      CAPTURE(x, y);
      CHECK(PixelAt(down, x, y) == std::array{255, 0, 0});
      CHECK(PixelAt(up, x, y) == std::array{255, 255, 255});
    }
  }
}

TEST_CASE("the light's spot on a mirror is a spot, also on a flat panel") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh black(gpu.Get(), Square({}));
  const Texture night(gpu.Get(), EvenPicture(0));
  Look look = MirrorLook({.bend = 0.8f, .power = 20.0f});
  look.gloss.specular = {.red = 1.0f, .green = 1.0f, .blue = 1.0f};
  look.gloss.power = 7.5f;
  const auto row = [&](const Texture* surroundings, float x) {
    Scene scene = SceneOf({At(black, 10.0f, look)});
    scene.surroundings = surroundings;
    // Down the road and a little to one side.
    scene.light.direction = ace::math::Normalized({.x = x, .z = 1.0f});
    const Picture picture = renderer.Draw(scene, SIZE, SIZE);
    return std::array{
        PixelAt(picture, 18, 32).at(0),
        PixelAt(picture, 32, 32).at(0),
        PixelAt(picture, 45, 32).at(0),
    };
  };
  const auto [left, middle, right] = row(&night, 0.0f);
  CHECK(middle > 120);
  CHECK(left < middle / 3);
  CHECK(right < middle / 3);
  // It moves with the light.
  const auto [leftNow, middleNow, rightNow] = row(&night, -1.0f);
  CHECK(rightNow > right + 30);
  CHECK(leftNow < 10);
  CHECK(middleNow < middle);
  // The original's, from the corners, is as bright all over the panel.
  const auto [leftOld, middleOld, rightOld] = row(nullptr, 0.0f);
  CHECK(std::abs(leftOld - middleOld) <= 6);
  CHECK(std::abs(rightOld - middleOld) <= 6);
}

TEST_CASE("the light's spot has no hard edge, also towards a low light") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh black(gpu.Get(), Square({}));
  const Texture night(gpu.Get(), EvenPicture(0));
  // Large enough for a panel seen almost from its edge.
  constexpr std::uint32_t LARGE = 1024;
  Look look = MirrorLook({.bend = 0.8f, .power = 20.0f});
  look.gloss.specular = {.red = 1.8f};
  // Lies almost flat before the viewer, as a machine's deck, and the light
  // comes from ahead, 12 degrees high.
  Scene scene = SceneOf({At(black, 10.0f, look)});
  scene.items.front().placement.orientation = ace::math::AroundX(
      GENERATE(1.2f, 1.3f, 1.4f, 1.5f, -1.2f, -1.3f, -1.4f, -1.5f));
  scene.surroundings = &night;
  scene.light.direction = ace::math::Normalized({.y = -0.21f, .z = -1.0f});
  scene.camera.halfHeight = 0.11f;
  scene.background = {.blue = 1.0f};
  const Picture picture = renderer.Draw(scene, LARGE, LARGE);
  // Down through the middle, on the panel, which has no blue.
  int steepest = 0;
  for (std::size_t y = 1; y < LARGE; ++y) {
    const auto here = PixelAt(picture, LARGE / 2, y);
    const auto before = PixelAt(picture, LARGE / 2, y - 1);
    if (here.at(2) == 0 && before.at(2) == 0) {
      steepest = std::max(steepest, std::abs(here.at(0) - before.at(0)));
    }
  }
  CHECK(steepest < 40);
}

TEST_CASE("a point light falls on what is near it and catches light") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  constexpr Look CATCHES{.catchesLight = true};
  const Picture unlit = renderer.Draw(SceneOf({At(mesh, 10.0f)}), SIZE, SIZE);
  // Right before the square's left edge, a sixteenth of a unit a pixel.
  const auto draw = [&](const Look& look, const Color& light, float z = 10.0f) {
    Scene scene = SceneOf({At(mesh, 10.0f, look)});
    scene.pointLight = {
        .position = {.x = -1.0f, .z = z},
        .color = light,
        .reach = 1.0f,
    };
    return renderer.Draw(scene, SIZE, SIZE);
  };
  constexpr Color BLUE{.blue = 2.0f};
  const Picture lit = draw(CATCHES, BLUE);
  // There as much lighter as the light says, in its color alone.
  CHECK(Near(PixelAt(lit, 16, 32), {.red = 0.8f, .green = 0.4f, .blue = 0.6f},
             4.0f));
  // Less and less farther away, and nothing at all out of its reach.
  int last = 255;
  for (std::size_t x = 16; x < 32; ++x) {
    CHECK(PixelAt(lit, x, 32).at(2) <= last);
    last = PixelAt(lit, x, 32).at(2);
  }
  for (std::size_t x = 33; x < 48; ++x) {
    CHECK(PixelAt(lit, x, 32) == PixelAt(unlit, x, 32));
  }
  CHECK(draw(CATCHES, BLUE, 8.9f).pixels == unlit.pixels);
  // A look that doesn't catch it stays as it was.
  CHECK(draw({}, BLUE).pixels == unlit.pixels);
}

TEST_CASE("a turned mesh far from its own middle is drawn where it stands") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  // A square that is 50 ahead of the mesh's own middle.
  std::vector<Vertex> corners = Square(ORANGE);
  for (Vertex& corner : corners) {
    corner.position.z += 50.0f;
  }
  const Mesh mesh(gpu.Get(), corners);
  // The mesh and the camera both turn to look along x.
  const auto pixel = [&](float x, float scale) {
    const ace::math::Orientation alongX = ace::math::AroundY(1.57079633f);
    const SceneItem item{
        .mesh = &mesh,
        .placement =
            {
                .position = {.x = x},
                .orientation = alongX,
                .scale = {.x = 1.0f, .y = 1.0f, .z = scale},
            },
    };
    Scene scene = SceneOf({item});
    scene.camera.orientation = alongX;
    return PixelAt(renderer.Draw(scene, SIZE, SIZE), 32, 32);
  };
  // Each time the square is 10 ahead of the camera: mirrored, it is 50
  // behind the mesh's middle.
  CHECK(Near(pixel(-40.0f, 1.0f), ORANGE));
  CHECK(Near(pixel(60.0f, -1.0f), ORANGE));
  // And here it is behind the camera.
  CHECK(pixel(-60.0f, 1.0f) == std::array{0, 0, 0});
}

TEST_CASE("there is a soft glow around what shines, and only around that") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  const Look shines{.blend = GENERATE(Blend::COVER, Blend::ADD), .glow = 1.0f};
  const Picture dull = renderer.Draw(SceneOf({At(mesh, 10.0f)}), SIZE, SIZE);
  const Picture lit =
      renderer.Draw(SceneOf({At(mesh, 10.0f, shines)}), SIZE, SIZE);
  // Black around the square without it.
  CHECK(PixelAt(dull, 14, 32) == std::array{0, 0, 0});
  CHECK(PixelAt(lit, 14, 32).at(0) > 25);
  // In its color, on both sides the same, and up and down nearly as wide.
  CHECK(PixelAt(lit, 14, 32).at(0) > PixelAt(lit, 14, 32).at(1));
  CHECK(PixelAt(lit, 14, 32).at(1) > PixelAt(lit, 14, 32).at(2));
  const int left = PixelAt(lit, 14, 32).at(0);
  const int above = PixelAt(lit, 32, 14).at(0);
  CHECK(std::abs(PixelAt(lit, 49, 32).at(0) - left) <= 2);
  CHECK(std::abs(PixelAt(lit, 32, 49).at(0) - above) <= 2);
  CHECK(std::abs(above - left) <= 8);
  // Less and less farther away.
  for (std::size_t x = 1; x < 15; ++x) {
    CHECK(PixelAt(lit, x, 32).at(0) >= PixelAt(lit, x - 1, 32).at(0));
  }
  CHECK(PixelAt(lit, 0, 32).at(0) < PixelAt(lit, 14, 32).at(0) / 2);
  // A scene without any glow is as if nothing shone.
  Scene without = SceneOf({At(mesh, 10.0f, shines)});
  without.hasGlow = false;
  CHECK(renderer.Draw(without, SIZE, SIZE).pixels == dull.pixels);
}

TEST_CASE("what stands before something that shines hides its glow's source") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  const Mesh wall(gpu.Get(),
                  Square({.red = 0.1f, .green = 0.1f, .blue = 0.1f}));
  // The wall covers all of it, and what is hidden doesn't glow around it.
  const Picture hidden = renderer.Draw(
      SceneOf({At(mesh, 10.0f, {.glow = 1.0f}), At(wall, 5.0f)}), SIZE, SIZE);
  const Picture plain =
      renderer.Draw(SceneOf({At(mesh, 10.0f), At(wall, 5.0f)}), SIZE, SIZE);
  CHECK(hidden.pixels == plain.pixels);
  // Beside the wall it shines over it.
  SceneItem beside = At(wall, 5.0f);
  beside.placement.position.x = 1.0f;
  const Picture partly = renderer.Draw(
      SceneOf({At(mesh, 10.0f, {.glow = 1.0f}), beside}), SIZE, SIZE);
  CHECK(PixelAt(partly, 34, 32).at(0) > 40);
}

TEST_CASE("the glow reaches as far everywhere in the picture") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  // In a wide picture with black above and below, the square in the middle
  // and near two of the corners. The picture is 180 pixels high, 10 to a
  // unit, and 20 from the top: twice as high as the small one, so that the
  // square covers as many of its pixels wherever it is.
  const auto draw = [&](float x, float y) {
    SceneItem item = At(mesh, 10.0f, {.glow = 1.0f});
    item.placement.position.x = x;
    item.placement.position.y = y;
    Scene scene = SceneOf({item});
    scene.camera.halfHeight = 0.9f;
    scene.aspect = 2.0f;
    return renderer.Draw(scene, 360, 220);
  };
  const Picture middle = draw(0.0f, 0.0f);
  const Picture right = draw(16.0f, 7.0f);
  const Picture left = draw(-16.0f, -7.0f);
  int brightest = 0;
  for (int y = -19; y <= 19; ++y) {
    for (int x = -19; x <= 19; ++x) {
      const auto at = [&](const Picture& picture, int across, int down) {
        const int column = 180 + across + x;
        const int row = 110 + down + y;
        return PixelAt(picture, static_cast<std::size_t>(column),
                       static_cast<std::size_t>(row));
      };
      const int wanted = at(middle, 0, 0).at(0);
      brightest = std::max(brightest, wanted);
      CHECK(std::abs(at(right, 160, -70).at(0) - wanted) <= 3);
      CHECK(std::abs(at(left, -160, 70).at(0) - wanted) <= 3);
    }
  }
  CHECK(brightest > 200);
  // Nothing on the black around the picture.
  for (std::size_t x = 0; x < 360; ++x) {
    CHECK(PixelAt(right, x, 19) == std::array{0, 0, 0});
    CHECK(PixelAt(left, x, 200) == std::array{0, 0, 0});
  }
}

TEST_CASE("the glow fades far away and ends") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  // As large in the picture wherever it is: from pixel 16 to pixel 48.
  const auto glowAt = [&](float distance) {
    SceneItem item = At(mesh, distance, {.glow = 1.0f});
    const float size = distance / 10.0f;
    item.placement.scale = {.x = size, .y = size, .z = size};
    return PixelAt(renderer.Draw(SceneOf({item}), SIZE, SIZE), 14, 32).at(0);
  };
  CHECK(glowAt(2000.0f) == glowAt(10.0f));
  CHECK(glowAt(4500.0f) < glowAt(2000.0f) - 20);
  CHECK(glowAt(4500.0f) > 20);
  CHECK(glowAt(7000.0f) == 0);
}

TEST_CASE("only the places of a texture glow that say so") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ace::render::WHITE));
  // Both halves are as bright, and the left one is a lamp.
  const Picture halves{
      .width = 2,
      .height = 1,
      .pixels = {200, 200, 200, 255, 200, 200, 200, 0},
  };
  const Texture texture(gpu.Get(), halves);
  SceneItem item = At(mesh, 10.0f, {.glow = 1.0f, .glowsInPlaces = true});
  item.texture = &texture;
  item.look.scaleU = 0.5f;
  item.look.moveU = 0.25f;
  const Picture picture = renderer.Draw(SceneOf({item}), SIZE, SIZE);
  CHECK(PixelAt(picture, 14, 32).at(0) >
        3 * std::max(1, PixelAt(picture, 49, 32).at(0)));
}

TEST_CASE("the glow is as wide on a large picture, and under the flat ones") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  Scene scene = SceneOf({At(mesh, 10.0f, {.glow = 1.0f})});
  const Picture small = renderer.Draw(scene, 256, 256);
  const Picture large = renderer.Draw(scene, 1024, 1024);
  CHECK(PixelAt(small, 56, 128).at(0) > 20);
  for (const std::size_t x : {16U, 32U, 48U, 56U}) {
    CHECK(std::abs(PixelAt(small, x, 128).at(0) -
                   PixelAt(large, 4 * x + 2, 514).at(0)) <= 6);
  }
  // A flat picture covers it: the race's display isn't lit.
  scene.flats.push_back({
      .to = {.right = 160.0f, .bottom = 480.0f},
      .tint = {.blue = 1.0f},
  });
  CHECK(PixelAt(renderer.Draw(scene, 256, 256), 56, 128) ==
        std::array{0, 0, 255});
}

TEST_CASE("fog covers what is far and takes lights away") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  Look look{.fog = Fog{.color = {.green = 1.0f}, .start = 5.0f, .end = 25.0f}};
  const auto middle = [&](float distance) {
    Scene scene = SceneOf({At(mesh, distance, look)});
    scene.background = {.blue = 0.5f};
    return PixelAt(renderer.Draw(scene, SIZE, SIZE), 32, 32);
  };
  CHECK(Near(middle(4.0f), ORANGE));
  CHECK(Near(middle(15.0f), {.red = 0.4f, .green = 0.7f, .blue = 0.1f}));
  CHECK(Near(middle(26.0f), {.green = 1.0f}));

  look.blend = Blend::ADD;
  CHECK(Near(middle(15.0f), {.red = 0.4f, .green = 0.2f, .blue = 0.6f}));
  CHECK(Near(middle(26.0f), {.blue = 0.5f}));
}

TEST_CASE("haze is as thick at the side as it is ahead") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  // How green the mesh is when it stands this far away and to the side.
  const auto greenAt = [&](float ahead, float aside, bool isAllAround) {
    const Fog fog{
        .color = {.green = 1.0f},
        .start = 5.0f,
        .end = 25.0f,
        .isAllAround = isAllAround,
    };
    SceneItem item = At(mesh, ahead, {.fog = fog});
    item.placement.position.x = aside;
    Scene scene = SceneOf({item});
    scene.camera.halfHeight = 1.5f;
    // The mesh's middle.
    const float x = 32.0f + 32.0f * aside / ahead / 1.5f;
    return PixelAt(renderer.Draw(scene, SIZE, SIZE),
                   static_cast<std::size_t>(x), 32)
        .at(1);
  };
  // 15 away: half of it.
  CHECK(std::abs(greenAt(15.0f, 0.0f, true) - 179) <= 2);
  CHECK(std::abs(greenAt(12.0f, 9.0f, true) - 179) <= 4);
  // As the original counts, only how far ahead.
  CHECK(std::abs(greenAt(15.0f, 0.0f, false) - 179) <= 2);
  CHECK(std::abs(greenAt(12.0f, 9.0f, false) - 156) <= 2);
}

TEST_CASE("added meshes brighten and don't hide what comes after") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh red(gpu.Get(), Square({.red = 0.6f}));
  const Mesh green(gpu.Get(), Square({.green = 0.4f}));
  const Look add{.blend = Blend::ADD};
  const Scene scene =
      SceneOf({At(green, 10.0f, add), At(red, 11.0f), At(green, 10.5f, add)});
  CHECK(Near(PixelAt(renderer.Draw(scene, SIZE, SIZE), 32, 32),
             {.red = 0.6f, .green = 0.4f}));
  const Scene twice =
      SceneOf({At(red, 11.0f), At(green, 10.0f, add), At(green, 10.5f, add)});
  CHECK(Near(PixelAt(renderer.Draw(twice, SIZE, SIZE), 32, 32),
             {.red = 0.6f, .green = 0.8f}));
}

TEST_CASE("a shade takes light away, and doesn't hide what comes after") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh orange(gpu.Get(), Square(ORANGE));
  const Mesh dark(gpu.Get(), Square({.red = 0.5f, .green = 0.25f}));
  const Mesh green(gpu.Get(), Square({.green = 0.4f}));
  const auto draw = [&](const std::vector<SceneItem>& items) {
    Scene scene = SceneOf(items);
    scene.background = {.red = 1.0f, .green = 1.0f, .blue = 1.0f};
    return PixelAt(renderer.Draw(scene, SIZE, SIZE), 32, 32);
  };
  Look shade{.blend = Blend::SHADE};
  constexpr Color SHADED{.red = 0.4f, .green = 0.3f, .blue = 0.2f};
  CHECK(Near(draw({At(orange, 11.0f), At(dark, 10.0f, shade)}), SHADED));
  CHECK(
      Near(draw({At(dark, 10.0f, shade), At(green, 10.5f)}), {.green = 0.4f}));
  // Behind something it takes nothing.
  CHECK(Near(draw({At(orange, 10.0f), At(dark, 11.0f, shade)}), ORANGE));
  // Fog takes it away, and doesn't shine by itself.
  shade.fog = Fog{.color = {.green = 1.0f}, .start = 1.0f, .end = 5.0f};
  CHECK(Near(draw({At(orange, 11.0f), At(dark, 10.0f, shade)}), ORANGE));
}

TEST_CASE("a shade hides nothing of a glow behind it") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh shining(gpu.Get(), Square(ORANGE));
  const Mesh black(gpu.Get(), Square({}));
  const auto beside = [&](const std::vector<SceneItem>& items) {
    return PixelAt(renderer.Draw(SceneOf(items), SIZE, SIZE), 32, 13);
  };
  const SceneItem lamp = At(shining, 10.0f, {.glow = 1.0f});
  const auto alone = beside({lamp});
  REQUIRE(alone.at(0) > 5);
  CHECK(beside({lamp, At(black, 9.0f, {.blend = Blend::SHADE})}) == alone);
}

TEST_CASE("a wireframe shows only the triangles' edges") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  const Scene scene = SceneOf({At(mesh, 10.0f, {.wireframe = true})});
  for (const int samples : {1, 4}) {
    CAPTURE(samples);
    renderer.Set({.samples = samples});
    const Picture picture = renderer.Draw(scene, SIZE, SIZE);
    // In pixels as bright as the mesh: with more samples a line's light is
    // spread over two.
    float drawn = 0.0f;
    for (std::size_t y = 0; y < SIZE; ++y) {
      for (std::size_t x = 0; x < SIZE; ++x) {
        drawn += static_cast<float>(PixelAt(picture, x, y).at(0)) /
                 (255.0f * ORANGE.red);
      }
    }
    // Four sides and a diagonal of 32 pixels each, give or take. A phone
    // draws the diagonal on both sides of it.
    CHECK(drawn > 100.0f);
    CHECK(drawn < 260.0f);
    CHECK(Near(PixelAt(picture, 24, 28), {}));
  }
}

TEST_CASE("a look can color a mesh and move its texture") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ace::render::WHITE));
  // Four columns: black, then red, then two black ones.
  const Texture texture(gpu.Get(), {
                                       .width = 4,
                                       .height = 1,
                                       .pixels =
                                           {
                                               0,
                                               0,
                                               0,
                                               255,
                                               255,
                                               0,
                                               0,
                                               255,  //
                                               0,
                                               0,
                                               0,
                                               255,
                                               0,
                                               0,
                                               0,
                                               255,
                                           },
                                   });
  SceneItem item = At(mesh, 10.0f,
                      {
                          .tint = {.red = 0.5f, .green = 1.0f, .blue = 1.0f},
                          .scaleU = 0.25f,
                          .moveU = 0.25f,
                      });
  item.texture = &texture;
  // The square shows the second column only. Half a pixel beside its middle
  // a bit of the next one, which is black, already counts: 1 part in 64.
  CHECK(Near(PixelAt(renderer.Draw(SceneOf({item}), SIZE, SIZE), 32, 32),
             {.red = 0.5f * 63.0f / 64.0f}));
  item.look.moveU = 0.75f;
  CHECK(Near(PixelAt(renderer.Draw(SceneOf({item}), SIZE, SIZE), 32, 32), {}));
}

TEST_CASE("a graphics processor takes the samples nearest to those wanted") {
  const auto nearest = [](int wanted, const std::vector<int>& possible) {
    return ace::render::NearestSamples(wanted, [&](int samples) {
      return std::ranges::find(possible, samples) != possible.end();
    });
  };
  for (const int wanted : {1, 2, 4}) {
    CHECK(nearest(wanted, {1, 2, 4}) == wanted);
    CHECK(nearest(wanted, {1}) == 1);
  }
  // Rather more than none: some can do four, but not two.
  CHECK(nearest(2, {1, 4}) == 4);
  CHECK(nearest(4, {1, 2}) == 2);
  CHECK(nearest(1, {1, 4}) == 1);
}

TEST_CASE("a slanted edge has values in between, an upright one has none") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  const Scene upright = SceneOf({At(mesh, 10.0f)});
  Scene slanted = upright;
  slanted.items.front().placement.orientation = ace::math::AroundZ(0.3f);
  // A flat picture whose sides lean by an eighth of the screen.
  Scene leaning;
  leaning.flats.push_back({
      .to = {.left = 100.0f, .top = 100.0f, .right = 400.0f, .bottom = 380.0f},
      .tint = ORANGE,
      .lean = 80.0f,
  });
  const auto between = [&](const Scene& scene) {
    const Picture picture = renderer.Draw(scene, SIZE, SIZE);
    int count = 0;
    for (std::size_t y = 0; y < SIZE; ++y) {
      for (std::size_t x = 0; x < SIZE; ++x) {
        const auto pixel = PixelAt(picture, x, y);
        count += Near(pixel, ORANGE) || Near(pixel, {}) ? 0 : 1;
      }
    }
    return count;
  };
  for (const int samples : {2, 4}) {
    CAPTURE(samples);
    renderer.Set({.samples = samples});
    // Two may be four; every graphics processor that we use can do four.
    CHECK(renderer.Samples() >= samples);
    // Four sides of 32 pixels.
    CHECK(between(slanted) > 60);
    CHECK(between(leaning) > 20);
    CHECK(between(upright) == 0);
  }
  renderer.Set({.samples = 1});
  CHECK(renderer.Samples() == 1);
  CHECK(between(slanted) == 0);
  CHECK(between(leaning) == 0);
}

TEST_CASE("how smooth it is can change from picture to picture") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  Scene scene = SceneOf({At(mesh, 10.0f, {.wireframe = true})});
  scene.items.front().placement.orientation = ace::math::AroundZ(0.3f);
  const auto draw = [&](int samples, std::uint32_t size) {
    renderer.Set({.samples = samples});
    return renderer.Draw(scene, size, size);
  };
  const Picture plain = draw(1, SIZE);
  const Picture smooth = draw(4, SIZE);
  CHECK(renderer.Samples() == 4);
  CHECK(plain != smooth);
  // Also with another size in between.
  CHECK(draw(4, 2 * SIZE).width == 2 * SIZE);
  CHECK(draw(1, SIZE) == plain);
  CHECK(draw(4, SIZE) == smooth);
}

TEST_CASE("the pictures of a sheet stay apart far away") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  // Four by four, all green but the one that shows.
  Picture sheet{.width = 256, .height = 256};
  for (std::size_t y = 0; y < sheet.height; ++y) {
    for (std::size_t x = 0; x < sheet.width; ++x) {
      const bool isShown = x / 64 == 1 && y / 64 == 2;
      const std::uint8_t red = isShown ? 255 : 0;
      const std::uint8_t green = isShown ? 0 : 255;
      sheet.pixels.insert(sheet.pixels.end(), {red, green, 0, 255});
    }
  }
  const Texture texture(gpu.Get(), sheet, Sizes::OF_SHEET);
  const Mesh mesh(gpu.Get(), Square(ace::render::WHITE));
  renderer.Set({.samples = 1});
  // 32 pixels wide, 8, 2 and one and a half: there the pixel lies near the
  // edge.
  for (const float distance : {10.0f, 40.0f, 160.0f, 213.0f}) {
    SceneItem item = At(mesh, distance);
    item.look = {
        .scaleU = 0.25f,
        .scaleV = 0.25f,
        .moveU = 0.25f,
        .moveV = 0.5f,
    };
    item.texture = &texture;
    CAPTURE(distance);
    const Picture picture = renderer.Draw(SceneOf({item}), SIZE, SIZE);
    CHECK(Near(PixelAt(picture, 32, 32), {.red = 1.0f}));
  }
}

TEST_CASE("a fine pattern far away comes out even") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ace::render::WHITE));
  const Texture texture(gpu.Get(), Checkers(64), Sizes::ALL);
  // 32 pixels for the texture's 64, and 13.
  for (const float distance : {10.0f, 25.0f}) {
    SceneItem item = At(mesh, distance);
    // A part that isn't whole, so that no pixel sees the same as the next.
    item.look.scaleU = 0.97f;
    item.look.scaleV = 0.97f;
    item.texture = &texture;
    const Scene scene = SceneOf({item});
    const auto spread = [&](bool isSmooth) {
      renderer.Set({.isSmoothFarAway = isSmooth});
      const Picture picture = renderer.Draw(scene, SIZE, SIZE);
      int least = 255;
      int most = 0;
      for (std::size_t y = 27; y < 37; ++y) {
        for (std::size_t x = 27; x < 37; ++x) {
          least = std::min(least, PixelAt(picture, x, y).at(0));
          most = std::max(most, PixelAt(picture, x, y).at(0));
        }
      }
      return most - least;
    };
    CHECK(spread(false) > 60);
    CHECK(spread(true) < 20);
  }
}

TEST_CASE("lines that run away from the camera stay apart far away") {
  // The ground, with lines along the way one looks.
  std::vector<Vertex> corners = Square(ace::render::WHITE);
  for (Vertex& corner : corners) {
    corner.position = {.x = corner.position.x, .z = corner.position.y + 1.0f};
    corner.u *= 8.0f;
    corner.v *= 40.0f;
  }
  Picture lines{.width = 64, .height = 64};
  for (std::size_t at = 0; at < lines.width * lines.height; ++at) {
    const std::uint8_t value = at / 8 % 2 == 0 ? 0 : 255;
    lines.pixels.insert(lines.pixels.end(), {value, value, value, 255});
  }
  // How much darker than the brightest the darkest pixel of a row is.
  const auto contrast = [&](const ace::render::Gpu& gpu) {
    PictureRenderer renderer(gpu);
    const Mesh mesh(gpu, corners);
    const Texture texture(gpu, lines, Sizes::ALL);
    SceneItem item = At(mesh, 1.0f);
    item.placement.position.y = -1.0f;
    item.placement.scale = {.x = 10.0f, .y = 1.0f, .z = 50.0f};
    item.texture = &texture;
    Scene scene = SceneOf({item});
    scene.camera.halfHeight = 0.1f;
    const Picture picture = renderer.Draw(scene, SIZE, SIZE);
    int least = 255;
    int most = 0;
    // 15 units away: a line is seven pixels wide, and a pixel shows 1 by 18
    // of the texture's.
    const std::size_t row = 53;
    for (std::size_t x = 10; x < 54; ++x) {
      least = std::min(least, PixelAt(picture, x, row).at(0));
      most = std::max(most, PixelAt(picture, x, row).at(0));
    }
    return most - least;
  };
  const TestGpu gpu;
  if (gpu.Get().HasAnisotropy()) {
    CHECK(contrast(gpu.Get()) > 200);
  }
  // As on a phone that can't.
  const ace::render::Gpu without({.isAnisotropic = false});
  CHECK_FALSE(without.HasAnisotropy());
  CHECK(contrast(without) < 100);
}

TEST_CASE("flat pictures keep their own pixels, also small ones") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Texture texture(gpu.Get(), Checkers(64), Sizes::ALL);
  Scene scene;
  scene.flats.push_back({
      .texture = &texture,
      .from = {.right = 64.0f, .bottom = 64.0f},
      .to = {.left = 100.0f, .top = 100.0f, .right = 300.0f, .bottom = 250.0f},
  });
  renderer.Set({.isSmoothFarAway = false});
  const Picture before = renderer.Draw(scene, SIZE, SIZE);
  renderer.Set({.isSmoothFarAway = true});
  CHECK(renderer.Draw(scene, SIZE, SIZE) == before);
}

TEST_CASE("a picture keeps its shape in the middle of what it is drawn into") {
  using ace::render::Area;
  using ace::render::AreaOf;
  constexpr float SHAPE = 4.0f / 3.0f;
  CHECK(AreaOf(SHAPE, 640, 480) == Area{.width = 640, .height = 480});
  CHECK(AreaOf(SHAPE, 1920, 1080) ==
        Area{.left = 240, .width = 1440, .height = 1080});
  CHECK(AreaOf(SHAPE, 600, 800) ==
        Area{.top = 175, .width = 600, .height = 450});
  CHECK(AreaOf(std::nullopt, 600, 800) == Area{.width = 600, .height = 800});
  CHECK(AreaOf(SHAPE, 1, 1) == Area{.width = 1, .height = 1});
}

TEST_CASE("a unit is as many pixels across as the area is wide") {
  using ace::render::AreaOf;
  using ace::render::PixelScale;
  using ace::render::PixelScaleOf;
  constexpr float SHAPE = 4.0f / 3.0f;
  CHECK(PixelScaleOf(AreaOf(SHAPE, 1920, 1080), SHAPE) ==
        PixelScale{.across = 2.25f, .down = 2.25f});
  // 1001 pixels high: 1335 wide, a little more than 4:3 of the height.
  CHECK(PixelScaleOf(AreaOf(SHAPE, 1400, 1001), SHAPE) ==
        PixelScale{.across = 1335.0f / 640.0f, .down = 1001.0f / 480.0f});
  // A wider picture has more units, not larger ones.
  CHECK(PixelScaleOf(AreaOf(2.0f, 1920, 960), 2.0f) ==
        PixelScale{.across = 2.0f, .down = 2.0f});
}

TEST_CASE("flat pictures are placed from a wide picture's own left edge") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  // 960 units wide.
  Scene scene{.aspect = 2.0f};
  scene.flats.push_back({
      .to = {.left = 240.0f, .right = 480.0f, .bottom = 480.0f},
      .tint = ORANGE,
  });
  const Picture picture = renderer.Draw(scene, SIZE * 2, SIZE);
  CHECK(Near(PixelAt(picture, 30, 32), {}));
  CHECK(Near(PixelAt(picture, 33, 32), ORANGE));
  CHECK(Near(PixelAt(picture, 62, 32), ORANGE));
  CHECK(Near(PixelAt(picture, 65, 32), {}));
}

TEST_CASE("flat pictures lie over the scene, and more can stand before them") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  // A sheet of two cells, four by four pixels each: red with a black middle,
  // and green.
  Picture sheet{.width = 8, .height = 4};
  for (std::size_t y = 0; y < 4; ++y) {
    for (std::size_t x = 0; x < 8; ++x) {
      const bool isHole = (x == 1 || x == 2) && (y == 1 || y == 2);
      const std::uint8_t red = x < 4 && !isHole ? 255 : 0;
      const std::uint8_t green = x < 4 ? 0 : 255;
      for (const std::uint8_t value : {red, green, std::uint8_t{0}}) {
        sheet.pixels.push_back(value);
      }
      sheet.pixels.push_back(255);
    }
  }
  const Texture texture(gpu.Get(), ace::assets::WithoutBlack(sheet));
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  // The square fills the middle, from pixel 16 to 48. The first cell covers
  // the left half of the screen, one pixel of it 8 by 16.
  Scene scene = SceneOf({At(mesh, 10.0f)});
  scene.background = {.blue = 1.0f};
  scene.flats.push_back({
      .texture = &texture,
      .from = {.right = 4.0f, .bottom = 4.0f},
      .to = {.right = 320.0f, .bottom = 480.0f},
      .tint = {.red = 0.5f, .green = 1.0f, .blue = 1.0f},
  });
  Picture picture = renderer.Draw(scene, SIZE, SIZE);
  CHECK(Near(PixelAt(picture, 2, 4), {.red = 0.5f}));
  // Nothing of the green cell beside it.
  CHECK(Near(PixelAt(picture, 31, 4), {.red = 0.5f}));
  // Through the hole, the background and the square.
  CHECK(Near(PixelAt(picture, 12, 32), {.blue = 1.0f}));
  CHECK(Near(PixelAt(picture, 18, 32), ORANGE));
  CHECK(Near(PixelAt(picture, 40, 32), ORANGE));

  // In front of the flat picture; behind the square it stays hidden.
  const Mesh green(gpu.Get(), Square({.green = 1.0f}));
  scene.front = {At(green, 5.0f)};
  scene.camera.halfHeight = 0.4f;
  CHECK(
      Near(PixelAt(renderer.Draw(scene, SIZE, SIZE), 20, 18), {.green = 1.0f}));
  scene.front = {At(green, 20.0f)};
  CHECK(Near(PixelAt(renderer.Draw(scene, SIZE, SIZE), 33, 33), ORANGE));

  // Or behind it, and seen through its hole.
  scene.front = {At(green, 5.0f)};
  scene.areFlatsOverFront = true;
  picture = renderer.Draw(scene, SIZE, SIZE);
  CHECK(Near(PixelAt(picture, 28, 18), {.red = 0.5f}));
  CHECK(Near(PixelAt(picture, 18, 32), {.green = 1.0f}));
  CHECK(Near(PixelAt(picture, 40, 18), {.green = 1.0f}));
  scene.areFlatsOverFront = false;

  // Over what is in front, too.
  scene.front = {At(green, 5.0f)};
  scene.top.push_back({
      .to = {.right = SIZE / 2.0f, .bottom = SIZE},
      .tint = {.red = 1.0f, .blue = 1.0f},
  });
  picture = renderer.Draw(scene, SIZE, SIZE);
  CHECK(Near(PixelAt(picture, 20, 18), {.red = 1.0f, .blue = 1.0f}));
  CHECK(Near(PixelAt(picture, 40, 18), {.green = 1.0f}));
}

TEST_CASE("beside a picture with a shape of its own it is black") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  Scene scene = SceneOf({At(mesh, 10.0f)});
  scene.background = {.blue = 1.0f};
  scene.aspect = 1.0f;
  const Picture picture = renderer.Draw(scene, SIZE * 2, SIZE);
  CHECK(Near(PixelAt(picture, 31, 32), {}));
  CHECK(Near(PixelAt(picture, 33, 32), {.blue = 1.0f}));
  CHECK(Near(PixelAt(picture, 64, 32), ORANGE));
  CHECK(Near(PixelAt(picture, 94, 32), {.blue = 1.0f}));
  CHECK(Near(PixelAt(picture, 97, 32), {}));
  // Something too near to fit stays within the picture.
  scene.items = {At(mesh, 1.5f)};
  CHECK(Near(PixelAt(renderer.Draw(scene, SIZE * 2, SIZE), 31, 32), {}));
}

TEST_CASE("a flat picture can add its light, and lean") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  Scene scene{.background = {.blue = 1.0f}};
  // The left half, whose top is farther right by a quarter of the screen.
  scene.flats.push_back({
      .to = {.right = 320.0f, .bottom = 480.0f},
      .tint = {.red = 0.5f},
      .blend = Blend::ADD,
      .lean = 160.0f,
  });
  const Picture picture = renderer.Draw(scene, SIZE, SIZE);
  CHECK(Near(PixelAt(picture, 24, 32), {.red = 0.5f, .blue = 1.0f}));
  CHECK(Near(PixelAt(picture, 4, 4), {.blue = 1.0f}));
  CHECK(Near(PixelAt(picture, 44, 4), {.red = 0.5f, .blue = 1.0f}));
  CHECK(Near(PixelAt(picture, 4, 60), {.red = 0.5f, .blue = 1.0f}));
  CHECK(Near(PixelAt(picture, 44, 60), {.blue = 1.0f}));
}
