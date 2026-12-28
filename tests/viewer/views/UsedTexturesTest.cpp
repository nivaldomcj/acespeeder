#include "MadeBitmap.hpp"
#include "assets/files/Files.hpp"
#include "render/MadeData.hpp"
#include "render/TestGpu.hpp"
#include "viewer/views/UsedTextures.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>
#include <vector>

using ace::viewer::ReadUsed;
using ace::viewer::UsedTexture;
using Kind = ace::viewer::UsedTexture::Kind;

TEST_CASE("a model's textures are named once each") {
  using ace::viewer::TexturesOf;
  const ace::assets::Model model{
      .materials =
          {
              {.texture = "b.bmp"},
              {},
              {.texture = "a.bmp"},
              {.texture = "b.bmp"},
          },
  };
  CHECK(TexturesOf(model, {}) == std::vector<std::string>{"b.bmp", "a.bmp"});
  // The game gives some models another one than their file does.
  CHECK(TexturesOf(model, {.texture = "c.bmp"}) ==
        std::vector<std::string>{"c.bmp"});
}

TEST_CASE("the textures say where they are from and how large they are") {
  const ace::tests::TestGpu gpu;
  const ace::tests::MadeData data({}, {"plain.bmp", "large.bmp", "wrong.bmp"});
  const std::filesystem::path enlarged = data.Path() / "enlarged";
  std::filesystem::create_directories(enlarged);
  using ace::tests::PlainBitmap;
  ace::assets::WriteFile(enlarged / "large.bmp", PlainBitmap(12, 8, 90));
  // Not of the original's shape, so the game passes it over.
  ace::assets::WriteFile(enlarged / "wrong.bmp", PlainBitmap(12, 12, 90));
  ace::assets::WriteFile(enlarged / "new.bmp", PlainBitmap(5, 6, 90));
  const ace::render::TextureCache originals(gpu.Get(),
                                            data.Path() / "textures");
  const ace::render::TextureCache drawn(gpu.Get(), data.Path() / "textures",
                                        enlarged);
  const std::vector<std::string> names{
      "plain.bmp", "large.bmp", "wrong.bmp", "new.bmp", "none.bmp",
  };
  const auto readAll = [&](const ace::render::TextureCache& cache) {
    std::vector<UsedTexture> all;
    all.reserve(names.size());
    for (const std::string& name : names) {
      all.push_back(ReadUsed(cache, originals, name));
    }
    return all;
  };
  CHECK(readAll(drawn) == std::vector<UsedTexture>{
                              {"plain.bmp", Kind::ORIGINAL, 3, 2},
                              {"large.bmp", Kind::ENLARGED, 12, 8},
                              {"wrong.bmp", Kind::ORIGINAL, 3, 2},
                              {"new.bmp", Kind::ADDED, 5, 6},
                              {"none.bmp", Kind::MISSING, 0, 0},
                          });
  CHECK(readAll(originals) == std::vector<UsedTexture>{
                                  {"plain.bmp", Kind::ORIGINAL, 3, 2},
                                  {"large.bmp", Kind::ORIGINAL, 3, 2},
                                  {"wrong.bmp", Kind::ORIGINAL, 3, 2},
                                  {"new.bmp", Kind::MISSING, 0, 0},
                                  {"none.bmp", Kind::MISSING, 0, 0},
                              });
}
