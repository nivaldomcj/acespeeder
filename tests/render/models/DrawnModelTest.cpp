#include "MadeBitmap.hpp"
#include "MadeBytes.hpp"
#include "PlayerFiles.hpp"
#include "assets/files/Files.hpp"
#include "render/TestGpu.hpp"
#include "render/models/DrawnModel.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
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
using ace::tests::PlainBitmap;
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

TEST_CASE("a face whose normal is wrong is lit as it lies") {
  // As four faces of the game's build5.x, which the original never lights.
  const TestGpu gpu;
  const TemporaryFolder folder("normals");
  TextureCache textures(gpu.Get(), folder.Path());
  // How red the middle of a square is that looks at the camera, in a light
  // that shines on it from there.
  const auto litWith = [&](const ace::math::Vector3& normal,
                           const ModelLook& look) {
    Model square = Square("");
    for (ace::assets::ModelTriangle& triangle : square.triangles) {
      for (ModelCorner& corner : triangle.corners) {
        corner.normal = normal;
      }
    }
    const DrawnModel model(gpu.Get(), square, look, textures);
    Scene scene;
    scene.camera.halfHeight = 0.1f;
    model.AddTo(scene.items, {});
    for (ace::render::SceneItem& item : scene.items) {
      item.look.isUnderSky = true;
    }
    scene.light = {
        .above = {},
        .around = {},
        .below = {},
        .color = {.red = 1.0f},
    };
    scene.skyLight = scene.light;
    const Picture picture = PictureRenderer(gpu.Get()).Draw(scene, 64, 64);
    return static_cast<int>(
        picture.pixels.at((32 * 64 + 40) * Picture::BYTES_PER_PIXEL));
  };
  const ModelLook unlit;
  const ModelLook lit{.shading = ace::render::Shading::SMOOTH};
  CHECK(litWith({.z = -1.0f}, unlit) == 255);
  CHECK(litWith({.z = 1.0f}, unlit) == 255);
  // Along the face is wrong too.
  CHECK(litWith({.x = 1.0f}, unlit) == 255);
  // One that leans only a little, as at a round edge, is right.
  CHECK(std::abs(litWith({.x = 0.6f, .z = -0.8f}, unlit) - 204) <= 1);
  // What the original lights is lit as there, whatever its normals say.
  CHECK(litWith({.z = 1.0f}, lit) == 0);
}

TEST_CASE("a model knows its middle and how far it reaches") {
  const TestGpu gpu;
  const TemporaryFolder folder("textures");
  TextureCache textures(gpu.Get(), folder.Path());
  const DrawnModel model(gpu.Get(), Square(""), {}, textures);
  CHECK(model.Middle() == ace::math::Vector3{.z = 10.0f});
  CHECK(std::abs(model.Radius() - 1.41421356f) < 1.0e-6f);
}

TEST_CASE("an enlarged texture takes the place of the original's") {
  const TestGpu gpu;
  const TemporaryFolder folder("textures");
  const TemporaryFolder enlarged("enlarged");
  const auto write = [](const TemporaryFolder& to, const std::string& name,
                        const std::vector<std::uint8_t>& content) {
    ace::assets::WriteFile(to.Path() / name, content);
  };
  for (const char* const name : {
           "road.bmp",
           "wall.bmp",
           "gate.bmp",
           "sky.bmp",
           "roof.bmp",
           "door.bmp",
           "sign.bmp",
       }) {
    write(folder, name, PlainBitmap(8, 4, 10));
  }
  write(enlarged, "Road.BMP", PlainBitmap(32, 16, 20));
  write(enlarged, "wall.bmp", PlainBitmap(8, 4, 20));
  // Not the same shape, not a whole number of times as large, smaller, and
  // no picture at all: the original's stay.
  write(enlarged, "gate.bmp", PlainBitmap(32, 8, 20));
  write(enlarged, "sky.bmp", PlainBitmap(12, 6, 20));
  write(enlarged, "roof.bmp", PlainBitmap(4, 2, 20));
  write(enlarged, "door.bmp", {'B', 'M'});
  // One that the original doesn't have is none of the game's.
  write(enlarged, "tree.bmp", PlainBitmap(8, 8, 20));

  const TextureCache textures(gpu.Get(), folder.Path(), enlarged.Path());
  const auto readFrom = [](const TextureCache& cache, const std::string& name) {
    const Picture picture = cache.Read(name).value_or(Picture{});
    return std::pair(picture.width,
                     picture.pixels.empty() ? 0 : int{picture.pixels.front()});
  };
  const auto read = [&](const std::string& name) {
    return readFrom(textures, name);
  };
  CHECK(read("road.bmp") == std::pair(std::size_t{32}, 20));
  CHECK(read("wall.bmp") == std::pair(std::size_t{8}, 20));
  for (const char* const name :
       {"gate.bmp", "sky.bmp", "roof.bmp", "door.bmp", "sign.bmp"}) {
    CAPTURE(name);
    CHECK(read(name) == std::pair(std::size_t{8}, 10));
  }
  CHECK(!textures.Read("tree.bmp"));

  // Without them, or without their folder, all are the original's.
  const std::pair original(std::size_t{8}, 10);
  CHECK(readFrom(TextureCache(gpu.Get(), folder.Path()), "road.bmp") ==
        original);
  CHECK(readFrom(
            TextureCache(gpu.Get(), folder.Path(), folder.Path() / "nothing"),
            "road.bmp") == original);
}

TEST_CASE("a picture that the original has none of can be added") {
  const TestGpu gpu;
  const TemporaryFolder folder("textures");
  const TemporaryFolder enlarged("enlarged");
  ace::assets::WriteFile(folder.Path() / "sky.bmp", PlainBitmap(8, 4, 10));
  ace::assets::WriteFile(enlarged.Path() / "Top.BMP", PlainBitmap(8, 8, 20));
  ace::assets::WriteFile(enlarged.Path() / "bad.bmp",
                         std::vector<std::uint8_t>{'B', 'M'});
  TextureCache textures(gpu.Get(), folder.Path(), enlarged.Path());
  const auto* const top = textures.FindAdded("top.bmp");
  CHECK(top != nullptr);
  CHECK(textures.FindAdded("top.bmp") == top);
  // Not the original's, nor one that is no picture or isn't there.
  CHECK(textures.FindAdded("sky.bmp") == nullptr);
  CHECK(textures.FindAdded("bad.bmp") == nullptr);
  CHECK(textures.FindAdded("none.bmp") == nullptr);
  CHECK(TextureCache(gpu.Get(), folder.Path()).FindAdded("top.bmp") == nullptr);
}

namespace {

  // A folder that only those who read through assets/files find, as an
  // Android app's data.
  class PackedFolder : public ace::assets::Package {
  public:
    explicit PackedFolder(std::filesystem::path folder)
        : folder(std::move(folder)) {}

    [[nodiscard]] bool Has(const std::string& name) const override {
      return std::filesystem::is_regular_file(folder / name);
    }

    [[nodiscard]] std::optional<std::string> Read(
        const std::string& name) const override {
      if (!Has(name)) {
        return std::nullopt;
      }
      return ace::assets::ReadTextFile(folder / name);
    }

    [[nodiscard]] std::optional<std::vector<std::string>> NamesIn(
        const std::string& name) const override {
      if (!std::filesystem::is_directory(folder / name)) {
        return std::nullopt;
      }
      std::vector<std::string> names;
      for (const auto& file : ace::assets::FilesIn(folder / name)) {
        names.push_back(file.filename().string());
      }
      return names;
    }

  private:
    std::filesystem::path folder;
  };

  // Mounted for as long as this is there.
  struct MountedAt {
    MountedAt(const std::filesystem::path& place,
              const std::filesystem::path& folder) {
      ace::assets::Mount(place, std::make_shared<PackedFolder>(folder));
    }
    ~MountedAt() {
      ace::assets::Mount({}, nullptr);
    }
    MountedAt(const MountedAt&) = delete;
    MountedAt& operator=(const MountedAt&) = delete;
    MountedAt(MountedAt&&) = delete;
    MountedAt& operator=(MountedAt&&) = delete;
  };

}  // namespace

TEST_CASE("the enlarged textures are found inside an app too") {
  const TestGpu gpu;
  const TemporaryFolder folder("packed");
  // No such folder where the program runs.
  const std::filesystem::path place("in-an-app");
  const std::filesystem::path data = folder.Path() / place;
  for (const char* const name : {"textures", "enlarged"}) {
    std::filesystem::create_directories(data / name);
  }
  ace::assets::WriteFile(data / "textures" / "sky.bmp", PlainBitmap(8, 4, 10));
  ace::assets::WriteFile(data / "enlarged" / "sky.bmp",
                         PlainBitmap(32, 16, 20));
  ace::assets::WriteFile(data / "enlarged" / "top.bmp", PlainBitmap(8, 8, 20));
  const MountedAt mounted(place, folder.Path());
  TextureCache textures(gpu.Get(), place / "textures", place / "enlarged");
  CHECK(textures.Read("sky.bmp").value_or(Picture{}).width == 32);
  CHECK(textures.FindAdded("top.bmp") != nullptr);
  // And without that folder all are the original's.
  const TextureCache without(gpu.Get(), place / "textures", place / "nothing");
  CHECK(without.Read("sky.bmp").value_or(Picture{}).width == 8);
}

TEST_CASE("a picture of our own is made once for each name") {
  const TestGpu gpu;
  const TemporaryFolder folder("textures");
  TextureCache textures(gpu.Get(), folder.Path());
  int made = 0;
  const auto make = [&made] {
    ++made;
    return Picture{.width = 1, .height = 1, .pixels = {1, 2, 3, 255}};
  };
  const auto* const one = textures.FindMade("one", make);
  REQUIRE(one != nullptr);
  CHECK(textures.FindMade("one", make) == one);
  CHECK(made == 1);
  CHECK(textures.FindMade("other", make) != one);
  CHECK(made == 2);
  // None of the game's.
  CHECK(textures.Find("one") == nullptr);
}

TEST_CASE("an added picture comes out even far away, as the others do") {
  const TestGpu gpu;
  const TemporaryFolder folder("textures");
  const TemporaryFolder enlarged("enlarged");
  constexpr std::uint32_t SIDE = 64;
  constexpr std::size_t HEADER = 54;
  // White and black lines, each a pixel wide.
  std::vector<std::uint8_t> lines = PlainBitmap(SIDE, SIDE, 255);
  for (std::size_t at = HEADER; at < lines.size(); at += 6) {
    std::fill_n(lines.begin() + static_cast<std::ptrdiff_t>(at), 3, 0);
  }
  ace::assets::WriteFile(enlarged.Path() / "top.bmp", lines);
  TextureCache textures(gpu.Get(), folder.Path(), enlarged.Path());
  // A square that fills the picture with some three of them to a pixel.
  using ace::render::Vertex;
  const auto corner = [](float x, float y) {
    return Vertex{
        .position = {.x = 200.0f * x, .y = 200.0f * y, .z = 100.0f},
        .normal = {.z = -1.0f},
        .u = 2.9f * x,
        .v = 2.9f * y,
    };
  };
  const ace::render::Mesh mesh(gpu.Get(), std::array{
                                              corner(-1, -1),
                                              corner(-1, 1),
                                              corner(1, 1),
                                              corner(-1, -1),
                                              corner(1, 1),
                                              corner(1, -1),
                                          });
  Scene scene;
  scene.items.push_back({
      .mesh = &mesh,
      .texture = textures.FindAdded("top.bmp"),
  });
  PictureRenderer renderer(gpu.Get());
  const Picture picture = renderer.Draw(scene, SIDE, SIDE);
  int least = 255;
  int most = 0;
  for (std::size_t i = 0; i < picture.pixels.size();
       i += Picture::BYTES_PER_PIXEL) {
    least = std::min<int>(least, picture.pixels.at(i));
    most = std::max<int>(most, picture.pixels.at(i));
  }
  CHECK(least > 90);
  CHECK(most < 165);
}
