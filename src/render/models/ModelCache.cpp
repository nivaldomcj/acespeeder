#include "render/models/ModelCache.hpp"

#include "assets/files/Files.hpp"
#include "assets/formats/Model.hpp"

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
    const assets::Model model = assets::ReadModel(
        assets::ReadTextFile(data / "models" / fileName), fileName);
    return models
        .emplace(key, DrawnModel(*gpu, model, LookOfModel(fileName), textures,
                                 palette))
        .first->second;
  }

  TextureCache& ModelCache::Textures() {
    return textures;
  }

}  // namespace ace::render
