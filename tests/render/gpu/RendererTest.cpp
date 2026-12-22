#include "render/TestGpu.hpp"
#include "render/gpu/Renderer.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <numbers>
#include <vector>

using ace::assets::Picture;
using ace::math::Vector3;
using ace::render::Blend;
using ace::render::Color;
using ace::render::Fog;
using ace::render::Look;
using ace::render::Mesh;
using ace::render::PictureRenderer;
using ace::render::Scene;
using ace::render::SceneItem;
using ace::render::Shading;
using ace::render::Texture;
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
    Scene scene{.items = items};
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

TEST_CASE("a wireframe shows only the triangles' edges") {
  const TestGpu gpu;
  PictureRenderer renderer(gpu.Get());
  const Mesh mesh(gpu.Get(), Square(ORANGE));
  const Picture picture = renderer.Draw(
      SceneOf({At(mesh, 10.0f, {.wireframe = true})}), SIZE, SIZE);
  std::size_t drawn = 0;
  for (std::size_t y = 0; y < SIZE; ++y) {
    for (std::size_t x = 0; x < SIZE; ++x) {
      drawn += Near(PixelAt(picture, x, y), ORANGE) ? 1U : 0U;
    }
  }
  // Four sides and a diagonal of 32 pixels each, give or take. A phone draws
  // the diagonal on both sides of it.
  CHECK(drawn > 130);
  CHECK(drawn < 260);
  CHECK(Near(PixelAt(picture, 24, 28), {}));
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
