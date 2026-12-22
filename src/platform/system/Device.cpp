#include "platform/system/Device.hpp"

#include <SDL3/SDL_touch.h>

namespace ace::platform {

  bool IsKeyPress(const SDL_Event& event) {
    return event.type == SDL_EVENT_KEY_DOWN &&
           event.key.scancode != SDL_SCANCODE_AC_BACK;
  }

  bool IsOnScreen(SDL_TouchID touch) {
    const SDL_TouchDeviceType type = SDL_GetTouchDeviceType(touch);
    return type != SDL_TOUCH_DEVICE_INDIRECT_ABSOLUTE &&
           type != SDL_TOUCH_DEVICE_INDIRECT_RELATIVE;
  }

}  // namespace ace::platform
