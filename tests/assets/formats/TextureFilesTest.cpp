#include "PlayerFiles.hpp"
#include "assets/files/DataError.hpp"
#include "assets/files/Files.hpp"
#include "assets/formats/Model.hpp"
#include "assets/formats/TextureFiles.hpp"

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <set>
#include <string>
#include <vector>

using ace::assets::DataError;
using ace::assets::Model;
using ace::assets::ReadModel;
using ace::assets::TextureFiles;
using ace::assets::WriteFile;
using ace::tests::GameFiles;
using ace::tests::TemporaryFolder;

TEST_CASE("textures are found whatever the case of their names") {
  const TemporaryFolder folder("textures");
  WriteFile(folder.Path() / "Wall1.BMP", "");
  const TextureFiles files(folder.Path());
  for (const char* const name : {"Wall1.BMP", "wall1.bmp", "WALL1.bmp"}) {
    INFO(name);
    CHECK(files.Find(name) == folder.Path() / "Wall1.BMP");
  }
  CHECK(files.Find("wall2.bmp") == std::nullopt);
  CHECK_THROWS_AS(TextureFiles(folder.Path() / "nothing"), DataError);
}

TEST_CASE("the textures a model lacks are listed once") {
  const TemporaryFolder folder("missing");
  WriteFile(folder.Path() / "wall.bmp", "");
  const Model model{
      .materials =
          {
              {.texture = "roof.bmp"},
              {.texture = ""},
              {.texture = "Wall.bmp"},
              {.texture = "door.bmp"},
              {.texture = "roof.bmp"},
          },
  };
  CHECK(TextureFiles(folder.Path()).MissingFor(model) ==
        std::vector<std::string>{"roof.bmp", "door.bmp"});
}

TEST_CASE("five of the game's models name a texture it doesn't have") {
  const TemporaryFolder folder("game_textures");
  for (const auto& [name, content] : GameFiles(".bmp")) {
    WriteFile(folder.Path() / name, content);
  }
  const TextureFiles files(folder.Path());
  std::set<std::string> models;
  for (const auto& [name, content] : GameFiles(".x")) {
    const std::string text(content.begin(), content.end());
    const std::vector<std::string> missing =
        files.MissingFor(ReadModel(text, name));
    if (!missing.empty()) {
      CHECK(missing == std::vector<std::string>{"Mapping1.bmp"});
      models.insert(name);
    }
  }
  CHECK(models == std::set<std::string>{"backfire.x", "box.x", "per.x",
                                        "ring.x", "special.x"});
}
