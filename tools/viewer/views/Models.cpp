#include "viewer/views/Models.hpp"

#include "assets/files/Files.hpp"

#include <utility>

namespace ace::viewer {

  Models::Models(const render::Gpu& gpu, std::filesystem::path data)
      : gpu(&gpu),
        data(std::move(data)),
        originals(gpu, this->data),
        enlarged(gpu, this->data, render::TextureSet::ENLARGED) {}

  const render::Gpu& Models::Gpu() const {
    return *gpu;
  }

  const std::filesystem::path& Models::Data() const {
    return data;
  }

  render::ModelCache& Models::With(render::TextureSet textures) {
    return textures == render::TextureSet::ENLARGED ? enlarged : originals;
  }

  bool Models::HasEnlarged() const {
    return assets::Exists(data / "enlarged");
  }

  std::vector<UsedTexture> Models::Used(render::TextureSet textures,
                                        std::span<const std::string> names) {
    std::vector<UsedTexture> all;
    for (const std::string& name : names) {
      const std::pair key(textures, name);
      auto found = used.find(key);
      if (found == used.end()) {
        found = used.emplace(key, ReadUsed(With(textures).Textures(),
                                           originals.Textures(), name))
                    .first;
      }
      all.push_back(found->second);
    }
    return all;
  }

}  // namespace ace::viewer
