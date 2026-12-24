#pragma once

#include "assets/formats/Model.hpp"
#include "render/models/DrawnModel.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <utility>

namespace ace::render {

  // Which textures the models have.
  enum class TextureSet : std::uint8_t {
    ORIGINAL,
    // The enlarged ones, as far as the data folder has them.
    ENLARGED,
  };

  // The game's models on the graphics processor, each brought over once,
  // when it is first needed. The Gpu must outlive it.
  class ModelCache {
  public:
    // data is the game's data folder.
    ModelCache(const Gpu& gpu, std::filesystem::path data,
               TextureSet set = TextureSet::ORIGINAL);

    // The model in this file. Throws DataError when there is none.
    const DrawnModel& Get(const std::string& fileName,
                          Palette palette = Palette::OWN);

    // The model itself, read anew each time.
    [[nodiscard]] assets::Model Read(const std::string& fileName) const;

    TextureCache& Textures();

  private:
    const Gpu* gpu;
    std::filesystem::path data;
    TextureCache textures;
    std::map<std::pair<std::string, Palette>, DrawnModel> models;
  };

}  // namespace ace::render
