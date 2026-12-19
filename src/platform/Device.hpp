#pragma once

#include <SDL3/SDL_platform_defines.h>

namespace ace::platform {

  // Whether this is built for phones and tablets: the game is played by
  // touch and always fills the screen.
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
  constexpr bool IS_PHONE = true;
#else
  constexpr bool IS_PHONE = false;
#endif

}  // namespace ace::platform
