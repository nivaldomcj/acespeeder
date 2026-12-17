#include "platform/DataPlace.hpp"

#include <SDL3/SDL.h>

#include <string>

namespace ace::platform {

  std::optional<std::filesystem::path> DataPlace() {
    const char* const base = SDL_GetBasePath();
    if (base == nullptr) {
      return std::nullopt;
    }
    // SDL's paths are UTF-8 everywhere; a plain string would be read in the
    // system's own encoding on Windows.
    const std::string folder = std::string(base) + "data";
    return std::filesystem::path(std::u8string(folder.begin(), folder.end()));
  }

}  // namespace ace::platform
