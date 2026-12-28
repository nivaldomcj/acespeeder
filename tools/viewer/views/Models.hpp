#pragma once

#include "render/gpu/Gpu.hpp"
#include "render/models/ModelCache.hpp"
#include "viewer/views/UsedTextures.hpp"

#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace ace::viewer {

  // The game's models with the one set of textures and with the other, for
  // all views, so that going from one to the next brings none over again. The
  // Gpu must outlive it.
  class Models {
  public:
    // data is the game's data folder.
    Models(const render::Gpu& gpu, std::filesystem::path data);

    [[nodiscard]] const render::Gpu& Gpu() const;
    [[nodiscard]] const std::filesystem::path& Data() const;

    render::ModelCache& With(render::TextureSet textures);
    // Whether the data folder has any enlarged textures.
    [[nodiscard]] bool HasEnlarged() const;
    // The textures of these names as they are drawn. Each is read only when it
    // is first asked for, as the enlarged ones take a moment.
    std::vector<UsedTexture> Used(render::TextureSet textures,
                                  std::span<const std::string> names);

  private:
    const render::Gpu* gpu;
    std::filesystem::path data;
    render::ModelCache originals;
    render::ModelCache enlarged;
    std::map<std::pair<render::TextureSet, std::string>, UsedTexture> used;
  };

}  // namespace ace::viewer
