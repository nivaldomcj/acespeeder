#include "render/models/ModelCache.hpp"

#include "assets/files/Files.hpp"

#include <utility>

namespace ace::render {

  ModelCache::ModelCache(const Gpu& gpu, std::filesystem::path data,
                         TextureSet set)
      : gpu(&gpu),
        data(std::move(data)),
        textures(gpu, this->data / "textures",
                 set == TextureSet::ENLARGED ? this->data / "enlarged"
                                             : std::filesystem::path()) {}

  const DrawnModel& ModelCache::Get(const std::string& fileName,
                                    Palette palette) {
    const std::pair key(fileName, palette);
    const auto found = models.find(key);
    if (found != models.end()) {
      return found->second;
    }
    return models
        .emplace(key, DrawnModel(*gpu, Read(fileName), LookOfModel(fileName),
                                 textures, palette))
        .first->second;
  }

  assets::Model ModelCache::Read(const std::string& fileName) const {
    return assets::ReadModel(assets::ReadTextFile(data / "models" / fileName),
                             fileName);
  }

  TextureCache& ModelCache::Textures() {
    return textures;
  }

}  // namespace ace::render
