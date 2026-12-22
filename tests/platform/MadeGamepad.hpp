#pragma once

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

namespace ace::tests {

  // A gamepad that SDL makes up: it comes and goes as a real one does, and
  // keeps what its motors were last told.
  class MadeGamepad {
  public:
    MadeGamepad() {
      SDL_VirtualJoystickDesc about;
      SDL_INIT_INTERFACE(&about);
      about.type = SDL_JOYSTICK_TYPE_GAMEPAD;
      about.naxes = SDL_GAMEPAD_AXIS_COUNT;
      about.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
      about.userdata = this;
      about.Rumble = [](void* self, Uint16 strong, Uint16 light) {
        auto* const pad = static_cast<MadeGamepad*>(self);
        pad->strong = strong;
        pad->light = light;
        return true;
      };
      id = SDL_AttachVirtualJoystick(&about);
      joystick = SDL_OpenJoystick(id);
      REQUIRE(joystick != nullptr);
    }
    ~MadeGamepad() {
      SDL_CloseJoystick(joystick);
      SDL_DetachVirtualJoystick(id);
    }
    MadeGamepad(const MadeGamepad&) = delete;
    MadeGamepad& operator=(const MadeGamepad&) = delete;
    MadeGamepad(MadeGamepad&&) = delete;
    MadeGamepad& operator=(MadeGamepad&&) = delete;

    [[nodiscard]] SDL_JoystickID Id() const {
      return id;
    }

    void Set(SDL_GamepadButton button, bool isDown) const {
      SDL_SetJoystickVirtualButton(joystick, button, isDown);
    }

    // From 0 to 0xFFFF each.
    [[nodiscard]] int Strong() const {
      return strong;
    }
    [[nodiscard]] int Light() const {
      return light;
    }
    [[nodiscard]] bool IsStill() const {
      return strong == 0 && light == 0;
    }

  private:
    SDL_JoystickID id = 0;
    SDL_Joystick* joystick = nullptr;
    int strong = 0;
    int light = 0;
  };

}  // namespace ace::tests
