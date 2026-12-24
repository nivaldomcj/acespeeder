#include "MadeBytes.hpp"
#include "PlayerFiles.hpp"
#include "assets/files/Files.hpp"
#include "render/TestGpu.hpp"
#include "render/models/DrawnModel.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

using ace::assets::Model;
using ace::assets::ModelCorner;
using ace::assets::Picture;
using ace::render::DrawnModel;
using ace::render::ModelLook;
using ace::render::Palette;
using ace::render::PictureRenderer;
using ace::render::Scene;
using ace::render::TextureCache;
using ace::tests::Add16;
using ace::tests::Add32;
using ace::tests::TemporaryFolder;
using ace::tests::TestGpu;

namespace {

  // A bitmap of 2 by 2 pixels: the top row is red and green, the bottom one
  // blue and white.
  std::string FourColors() {
    std::vector<std::uint8_t> bitmap{'B', 'M'};
    Add32(bitmap, 70);
    Add32(bitmap, 0);
    Add32(bitmap, 54);
    Add32(bitmap, 40);
    Add32(bitmap, 2);
    Add32(bitmap, 2);
    Add16(bitmap, 1);
    Add16(bitmap, 24);
    for (int i = 0; i < 6; ++i) {
      Add32(bitmap, 0);
    }
    // The bottom row first; blue, green, red; each row filled to 8 bytes.
    for (const int value : {
             255,
             0,
             0,
             255,
             255,
             255,
             0,
             0,  //
             0,
             0,
             255,
             0,
             255,
             0,
             0,
             0,
         }) {
      bitmap.push_back(static_cast<std::uint8_t>(value));
    }
    return {bitmap.begin(), bitmap.end()};
  }

  // A square that faces a viewer at the origin. Its texture's places are as
  // in a model file: v is 0 at the bottom.
  Model Square(std::string_view texture) {
    const auto corner = [](float x, float y) {
      return ModelCorner{
          .position = {.x = x, .y = y, .z = 10.0f},
          .u = (x + 1.0f) / 2.0f,
          .v = (y + 1.0f) / 2.0f,
      };
    };
    Model model;
    model.materials.push_back({
        .color = {.red = 1.0f, .green = 1.0f, .blue = 1.0f},
        .texture = std::string(texture),
    });
    model.triangles.push_back({
        .corners = {corner(-1, -1), corner(-1, 1), corner(1, 1)},
    });
    model.triangles.push_back({
        .corners = {corner(-1, -1), corner(1, 1), corner(1, -1)},
    });
    return model;
  }

  // The main color at a quarter of the picture's corners: top left, top
  // right, bottom left, bottom right.
  std::string ColorsOf(const TestGpu& gpu, TextureCache& textures,
                       std::string_view texture, const ModelLook& look) {
    constexpr std::uint32_t SIZE = 64;
    const DrawnModel model(gpu.Get(), Square(texture), look, textures);
    Scene scene;
    scene.camera.halfHeight = 0.1f;
    model.AddTo(scene.items, {});
    const Picture picture = PictureRenderer(gpu.Get()).Draw(scene, SIZE, SIZE);
    std::string colors;
    for (const std::size_t y : {std::size_t{16}, std::size_t{48}}) {
      for (const std::size_t x : {std::size_t{16}, std::size_t{48}}) {
        const std::size_t at = (y * SIZE + x) * Picture::BYTES_PER_PIXEL;
        const bool red = picture.pixels.at(at) > 200;
        const bool green = picture.pixels.at(at + 1) > 200;
        const bool blue = picture.pixels.at(at + 2) > 200;
        if (red && green && blue) {
          colors += 'W';
        } else if (red) {
          colors += 'R';
        } else if (green) {
          colors += 'G';
        } else {
          colors += blue ? 'B' : '-';
        }
      }
    }
    return colors;
  }

}  // namespace

TEST_CASE("a model in greys has none of its own colors left") {
  const TestGpu gpu;
  const TemporaryFolder folder("greys");
  ace::assets::WriteFile(folder.Path() / "four.bmp", FourColors());
  TextureCache textures(gpu.Get(), folder.Path());
  Model square = Square("four.bmp");
  square.materials.front().color = {.red = 1.0f, .green = 0.8f, .blue = 0.6f};
  const auto draw = [&](Palette palette) {
    const DrawnModel model(gpu.Get(), square, {}, textures, palette);
    Scene scene;
    scene.camera.halfHeight = 0.1f;
    model.AddTo(scene.items, {});
    return PictureRenderer(gpu.Get()).Draw(scene, 64, 64);
  };
  // How far the colors of any pixel are apart.
  const auto mostColorful = [](const Picture& picture) {
    int most = 0;
    for (std::size_t at = 0; at < picture.pixels.size();
         at += Picture::BYTES_PER_PIXEL) {
      const auto [low, high] = std::minmax({
          picture.pixels.at(at),
          picture.pixels.at(at + 1),
          picture.pixels.at(at + 2),
      });
      most = std::max(most, high - low);
    }
    return most;
  };
  CHECK(mostColorful(draw(Palette::OWN)) > 200);
  const Picture greys = draw(Palette::GREYS);
  CHECK(mostColorful(greys) <= 1);
  // The white corner shows how light the model's own color is, 0.837 of 255,
  // with a little of its darker neighbors.
  const int corner = greys.pixels.at((48 * 64 + 48) * Picture::BYTES_PER_PIXEL);
  CHECK(std::abs(corner - 213) <= 6);
}

TEST_CASE("a model's texture is the right way up, an effect's is as stored") {
  const TestGpu gpu;
  const TemporaryFolder folder("textures");
  ace::assets::WriteFile(folder.Path() / "four.bmp", FourColors());
  TextureCache textures(gpu.Get(), folder.Path());
  CHECK(ColorsOf(gpu, textures, "four.bmp", {}) == "RGBW");
  // The look's texture counts, not the file's, and v runs from its top.
  ModelLook look{.texture = "four.bmp"};
  CHECK(ColorsOf(gpu, textures, "other.bmp", look) == "BWRG");
  look.swapsTexture = true;
  CHECK(ColorsOf(gpu, textures, "other.bmp", look) == "GWRB");
  // Without its texture a model only has its color.
  CHECK(ColorsOf(gpu, textures, "other.bmp", {}) == "WWWW");
}

TEST_CASE("a model knows its middle and how far it reaches") {
  const TestGpu gpu;
  const TemporaryFolder folder("textures");
  TextureCache textures(gpu.Get(), folder.Path());
  const DrawnModel model(gpu.Get(), Square(""), {}, textures);
  CHECK(model.Middle() == ace::math::Vector3{.z = 10.0f});
  CHECK(std::abs(model.Radius() - 1.41421356f) < 1.0e-6f);
}
