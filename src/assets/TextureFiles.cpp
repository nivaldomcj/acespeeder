#include "assets/TextureFiles.hpp"

#include "assets/DataError.hpp"

#include <algorithm>

namespace ace::assets {

  namespace {

    // Only A to Z: the game's file names have no other capitals.
    std::string ToLower(std::string_view name) {
      std::string lower(name);
      for (char& c : lower) {
        if (c >= 'A' && c <= 'Z') {
          c = static_cast<char>(c - 'A' + 'a');
        }
      }
      return lower;
    }

  }  // namespace

  TextureFiles::TextureFiles(const std::filesystem::path& folder) {
    try {
      for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        files.emplace(ToLower(entry.path().filename().string()), entry.path());
      }
    } catch (const std::filesystem::filesystem_error&) {
      throw DataError("cannot read " + folder.string());
    }
  }

  std::optional<std::filesystem::path> TextureFiles::Find(
      std::string_view name) const {
    const auto found = files.find(ToLower(name));
    if (found == files.end()) {
      return std::nullopt;
    }
    return found->second;
  }

  std::vector<std::string> TextureFiles::MissingFor(const Model& model) const {
    std::vector<std::string> missing;
    for (const ModelMaterial& material : model.materials) {
      const std::string& name = material.texture;
      if (!name.empty() && !Find(name) &&
          std::ranges::find(missing, name) == missing.end()) {
        missing.push_back(name);
      }
    }
    return missing;
  }

}  // namespace ace::assets
