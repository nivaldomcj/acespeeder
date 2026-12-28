#include "viewer/pictures/PictureFile.hpp"

#include "assets/files/Files.hpp"
#include "render/gpu/Gpu.hpp"

#include <SDL3/SDL.h>

#include <format>
#include <memory>

namespace ace::viewer {

  std::filesystem::path PathOf(std::string_view text) {
    return {std::u8string(text.begin(), text.end())};
  }

  std::string TextOf(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
  }

  void WritePicture(assets::Picture picture,
                    const std::filesystem::path& file) {
    const auto width = static_cast<int>(picture.width);
    const auto height = static_cast<int>(picture.height);
    const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
        SDL_CreateSurfaceFrom(
            width, height, SDL_PIXELFORMAT_RGBA32, picture.pixels.data(),
            width * static_cast<int>(assets::Picture::BYTES_PER_PIXEL)),
        SDL_DestroySurface);
    if (!surface || !SDL_SavePNG(surface.get(), TextOf(file).c_str())) {
      throw render::RenderError("writing " + TextOf(file));
    }
  }

  std::filesystem::path FreePlace(const std::filesystem::path& folder,
                                  std::string_view name) {
    std::filesystem::path place = folder / std::format("{}.png", name);
    for (int number = 2; assets::Exists(place); ++number) {
      place = folder / std::format("{}_{}.png", name, number);
    }
    return place;
  }

}  // namespace ace::viewer
