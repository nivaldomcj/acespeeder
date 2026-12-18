#include "platform/SavePlace.hpp"

#include <SDL3/SDL.h>

#include <memory>
#include <string>

namespace ace::platform {

  std::optional<std::filesystem::path> SavePlace() {
    // The same names as the iOS app's bundle (CMakeLists.txt): SDL makes
    // the folder when it is missing.
    const std::unique_ptr<char, decltype(&SDL_free)> folder(
        SDL_GetPrefPath("nivaldomcj", "AceSpeeder"), &SDL_free);
    if (!folder) {
      return std::nullopt;
    }
    // SDL's paths are UTF-8 everywhere; a plain string would be read in the
    // system's own encoding on Windows.
    const std::string file = std::string(folder.get()) + "savedata.dat";
    return std::filesystem::path(std::u8string(file.begin(), file.end()));
  }

}  // namespace ace::platform
