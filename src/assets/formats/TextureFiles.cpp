#include "assets/formats/TextureFiles.hpp"

#include "assets/files/Files.hpp"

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
    for (const std::filesystem::path& file : FilesIn(folder)) {
      files.emplace(ToLower(file.filename().string()), file);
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
