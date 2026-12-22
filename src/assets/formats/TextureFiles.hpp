#pragma once

#include "assets/formats/Model.hpp"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ace::assets {

  // The pictures in a folder, found by the names the models give them.
  // Upper and lower case count as the same, as on Windows.
  class TextureFiles {
  public:
    // Throws DataError when the folder can't be read.
    explicit TextureFiles(const std::filesystem::path& folder);

    // The file of this name, if there is one.
    [[nodiscard]] std::optional<std::filesystem::path> Find(
        std::string_view name) const;

    // The textures the model names and the folder doesn't have, each once.
    // The game's own files lack one, so this is nothing to stop for.
    [[nodiscard]] std::vector<std::string> MissingFor(const Model& model) const;

  private:
    // By name in lower case.
    std::map<std::string, std::filesystem::path> files;
  };

}  // namespace ace::assets
