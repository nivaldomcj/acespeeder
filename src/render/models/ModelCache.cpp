#include "render/models/ModelCache.hpp"

#include "assets/files/Files.hpp"
#include "assets/formats/Model.hpp"

#include <utility>

namespace ace::render {

  ModelCache::ModelCache(const Gpu& gpu, std::filesystem::path data)
      : gpu(&gpu),
        data(std::move(data)),
        textures(gpu, this->data / "textures") {}

  const DrawnModel& ModelCache::Get(const std::string& fileName) {
    const auto found = models.find(fileName);
    if (found != models.end()) {
      return found->second;
    }
    const assets::Model model = assets::ReadModel(
        assets::ReadTextFile(data / "models" / fileName), fileName);
    return models
        .emplace(fileName,
                 DrawnModel(*gpu, model, LookOfModel(fileName), textures))
        .first->second;
  }

  TextureCache& ModelCache::Textures() {
    return textures;
  }

}  // namespace ace::render
