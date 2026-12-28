#pragma once

#include "assets/formats/Model.hpp"
#include "render/models/DrawnModel.hpp"
#include "render/models/ModelLook.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ace::viewer {

  // A texture that something is drawn with.
  struct UsedTexture {
    enum class Kind : std::uint8_t {
      ORIGINAL,
      ENLARGED,
      // The original has none of this name.
      ADDED,
      // Asked for, but there is none.
      MISSING,
    };

    std::string name;
    Kind kind = Kind::MISSING;
    // In pixels.
    std::size_t width = 0;
    std::size_t height = 0;

    bool operator==(const UsedTexture&) const = default;
  };

  // The names of the textures a model is drawn with, each once.
  std::vector<std::string> TexturesOf(const assets::Model& model,
                                      const render::ModelLook& look);

  // What one cache draws for this name, compared with the originals, which
  // the other has. Reads the files.
  UsedTexture ReadUsed(const render::TextureCache& drawn,
                       const render::TextureCache& originals,
                       const std::string& name);

}  // namespace ace::viewer
