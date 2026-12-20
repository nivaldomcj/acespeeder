#pragma once

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_platform_defines.h>

namespace ace::platform {

  // Whether this is built for phones and tablets: the game is played by
  // touch and always fills the screen.
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
  constexpr bool IS_PHONE = true;
#else
  constexpr bool IS_PHONE = false;
#endif

  // A keyboard's key pressed down: not a phone's own way back, which is a
  // button or a swipe of the phone itself.
  bool IsKeyPress(const SDL_Event& event);

  // Whether the fingers of this touch device are on the screen: a
  // trackpad's are not.
  bool IsOnScreen(SDL_TouchID touch);

}  // namespace ace::platform
