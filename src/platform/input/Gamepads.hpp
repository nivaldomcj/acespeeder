#pragma once

#include "game/base/Controls.hpp"
#include "game/race/Vibration.hpp"

#include <SDL3/SDL.h>

#include <bitset>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>

namespace ace::platform {

  // Every gamepad that is plugged in works the game, next to the keyboard.
  // They can come and go at any time. The directions are on the left stick
  // and the directional pad. As on the original's joystick, the buttons push
  // and go back in turn: A and X push, B goes back, and so does Y but in a
  // race, where it picks the next view. The right shoulder and trigger push
  // too, the left shoulder goes back. In a race the left trigger brakes, and
  // so does down. Back, or Select, is no button of the game: it shows the
  // counter of pictures.
  class Gamepads {
  public:
    // What the buttons do on the screen the game is on.
    struct Use {
      // Start pauses a race or ends the pause; everywhere else it goes on.
      bool canPause = false;
      // In a race that the player drives: it goes into its pause when the
      // gamepad they use is gone, and down brakes.
      bool isRacing = false;
      // What Y picks; without it Y goes back.
      std::optional<game::Control> nextView;
    };

    void HandleEvent(const SDL_Event& event);

    // The controls for the next tick, as Keyboard's.
    game::ControlSet TakeControls(const Use& use);

    // Runs the motors of the gamepad in use, if there is one, until the next
    // tick says otherwise. Without one it ends soon by itself.
    void Vibrate(const game::Motors& motors);

  private:
    struct Close {
      void operator()(SDL_Gamepad* gamepad) const {
        SDL_CloseGamepad(gamepad);
      }
    };
    struct Pad {
      std::unique_ptr<SDL_Gamepad, Close> gamepad;
      std::bitset<SDL_GAMEPAD_BUTTON_COUNT> buttons;
      // What the stick and the triggers hold down.
      game::ControlSet leaning;
    };

    void Press(const SDL_GamepadButtonEvent& button);
    void Lean(const SDL_GamepadAxisEvent& axis);
    void Remove(SDL_JoystickID id);
    void Run(SDL_JoystickID id, const game::Motors& motors);
    // The player plays with this one now, or with none.
    void Take(std::optional<SDL_JoystickID> id);
    // The same gamepad connected in another way, if there is one. Only
    // where SDL knows its serial number: on a Mac and on Windows, not on
    // Linux, Android and iOS by Bluetooth.
    [[nodiscard]] std::optional<SDL_JoystickID> TwinOf(SDL_JoystickID id) const;

    std::map<SDL_JoystickID, Pad> pads;
    game::ControlSet tapped;
    bool isStartTapped = false;
    bool isYTapped = false;
    // The one that did something last, until another device does.
    std::optional<SDL_JoystickID> inUse;
    // It is gone, and the player hasn't used anything else since.
    bool isLost = false;
    // The one whose motors run.
    std::optional<SDL_JoystickID> vibrating;
  };

}  // namespace ace::platform
