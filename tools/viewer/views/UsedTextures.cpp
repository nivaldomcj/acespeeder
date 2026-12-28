#include "viewer/views/UsedTextures.hpp"

#include <algorithm>

namespace ace::viewer {

  std::vector<std::string> TexturesOf(const assets::Model& model,
                                      const render::ModelLook& look) {
    if (!look.texture.empty()) {
      return {look.texture};
    }
    std::vector<std::string> names;
    for (const assets::ModelMaterial& material : model.materials) {
      if (!material.texture.empty() &&
          std::ranges::find(names, material.texture) == names.end()) {
        names.push_back(material.texture);
      }
    }
    return names;
  }

  UsedTexture ReadUsed(const render::TextureCache& drawn,
                       const render::TextureCache& originals,
                       const std::string& name) {
    UsedTexture texture{.name = name};
    const auto original = originals.Read(name);
    const auto picture = original ? drawn.Read(name) : drawn.ReadAdded(name);
    if (!picture) {
      return texture;
    }
    texture.width = picture->width;
    texture.height = picture->height;
    if (!original) {
      texture.kind = UsedTexture::Kind::ADDED;
    } else if (picture->width > original->width) {
      texture.kind = UsedTexture::Kind::ENLARGED;
    } else {
      texture.kind = UsedTexture::Kind::ORIGINAL;
    }
    return texture;
  }

}  // namespace ace::viewer
