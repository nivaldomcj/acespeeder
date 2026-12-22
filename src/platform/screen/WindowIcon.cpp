#include "platform/screen/WindowIcon.hpp"

#include <memory>
#include <string>

namespace ace::platform {

  void ShowIcon([[maybe_unused]] SDL_Window* window) {
#ifdef SDL_PLATFORM_LINUX
    const char* const base = SDL_GetBasePath();
    if (base == nullptr) {
      return;
    }
    const std::string file = std::string(base) + "AceSpeeder.png";
    const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> icon(
        SDL_LoadPNG(file.c_str()), &SDL_DestroySurface);
    // A development build has none, and not every desktop shows one.
    if (icon) {
      SDL_SetWindowIcon(window, icon.get());
    }
#endif
  }

}  // namespace ace::platform
