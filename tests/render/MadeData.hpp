#pragma once

#include "MadeBitmap.hpp"
#include "MadeTexts.hpp"
#include "PlayerFiles.hpp"
#include "assets/files/Files.hpp"
#include "assets/formats/GameText.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ace::tests {

  constexpr std::string_view MADE_MODEL = R"(xof 0302txt 0032
Mesh {
 3;
 0.0;0.0;0.0;,
 0.0;1.0;0.0;,
 1.0;1.0;0.0;;
 1;
 3;0,1,2;;
 MeshNormals {
  1;
  0.0;0.0;-1.0;;
  1;
  3;0,0,0;;
 }
 MeshTextureCoords {
  3;
  0.0;0.0;,
  0.0;1.0;,
  1.0;1.0;;
 }
 MeshMaterialList {
  1;
  1;
  0;;
  Material {
   1.0;1.0;1.0;1.0;;
   1.0;
   0.0;0.0;0.0;;
   0.0;0.0;0.0;;
  }
 }
}
)";

  // A data folder with a made-up triangle for every model asked for, a small
  // picture for every one of these, and texts of our own.
  class MadeData {
  public:
    explicit MadeData(const std::vector<std::string>& models,
                      const std::vector<std::string>& pictures = {}) {
      std::filesystem::create_directories(folder.Path() / "models");
      std::filesystem::create_directories(folder.Path() / "textures");
      for (const std::string& model : models) {
        assets::WriteFile(folder.Path() / "models" / model, MADE_MODEL);
      }
      for (const std::string& picture : pictures) {
        assets::WriteFile(folder.Path() / "textures" / picture, SmallBitmap());
      }
      assets::WriteFile(folder.Path() / "texts.txt",
                        assets::GameText(MadeTexts()).Write());
    }

    [[nodiscard]] const std::filesystem::path& Path() const {
      return folder.Path();
    }

  private:
    TemporaryFolder folder{"course"};
  };

}  // namespace ace::tests
