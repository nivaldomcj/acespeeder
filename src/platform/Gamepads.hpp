#pragma once

#include "game/Controls.hpp"

#include <SDL3/SDL.h>

#include <bitset>
#include <cstddef>
#include <map>
#include <memory>

namespace ace::platform {

  // Every gamepad that is plugged in works the game, next to the keyboard.
  // They can come and go at any time. The directions are on the left stick
  // and the directional pad. As on the original's joystick, the buttons push
  // and go back in turn: A and X push, B and Y go back. The right shoulder
  // and trigger push too, the left shoulder and Back go back.
  class Gamepads {
  public:
    void HandleEvent(const SDL_Event& event);

    // The controls for the next tick, as Keyboard's. Start goes back where
    // that pauses a race or ends the pause, and goes on everywhere else.
    game::ControlSet TakeControls(bool canPause);

  private:
    struct Close {
      void operator()(SDL_Gamepad* gamepad) const {
        SDL_CloseGamepad(gamepad);
      }
    };
    struct Pad {
      std::unique_ptr<SDL_Gamepad, Close> gamepad;
      std::bitset<SDL_GAMEPAD_BUTTON_COUNT> buttons;
      // What the stick and the trigger hold down.
      game::ControlSet leaning;
    };

    void Press(Pad& pad, const SDL_GamepadButtonEvent& button);
    void Lean(Pad& pad, const SDL_GamepadAxisEvent& axis);

    std::map<SDL_JoystickID, Pad> pads;
    game::ControlSet tapped;
    bool isStartTapped = false;
  };

}  // namespace ace::platform
