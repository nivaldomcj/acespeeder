#include "platform/SystemFont.hpp"

#include <SDL3/SDL.h>

#include <system_error>

namespace ace::platform {

  std::optional<std::filesystem::path> SystemFont(FontName name) {
    std::filesystem::path path;
#ifdef SDL_PLATFORM_MACOS
    path = "/System/Library/Fonts/Supplemental";
    path /= name == FontName::ARIAL ? "Arial.ttf" : "Arial Black.ttf";
#elif defined(SDL_PLATFORM_WINDOWS)
    path = "C:/Windows/Fonts";
    path /= name == FontName::ARIAL ? "arial.ttf" : "ariblk.ttf";
#else
    static_cast<void>(name);
#endif
    std::error_code ignored;
    return std::filesystem::exists(path, ignored) ? std::optional(path)
                                                  : std::nullopt;
  }

}  // namespace ace::platform
