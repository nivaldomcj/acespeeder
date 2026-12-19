#include "platform/Gamepads.hpp"

#include <algorithm>
#include <array>

namespace ace::platform {

  namespace {

    using game::Control;
    using game::ControlSet;

    struct Button {
      SDL_GamepadButton button = SDL_GAMEPAD_BUTTON_INVALID;
      Control control = Control::UP;
    };

    // Original: 0x410d40, for a joystick's first six buttons.
    constexpr std::array BUTTONS{
        Button{.button = SDL_GAMEPAD_BUTTON_DPAD_UP, .control = Control::UP},
        Button{
            .button = SDL_GAMEPAD_BUTTON_DPAD_DOWN,
            .control = Control::DOWN,
        },
        Button{
            .button = SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
            .control = Control::RIGHT,
        },
        Button{
            .button = SDL_GAMEPAD_BUTTON_DPAD_LEFT,
            .control = Control::LEFT,
        },
        Button{.button = SDL_GAMEPAD_BUTTON_SOUTH, .control = Control::BUTTON},
        Button{.button = SDL_GAMEPAD_BUTTON_WEST, .control = Control::BUTTON},
        Button{
            .button = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
            .control = Control::BUTTON,
        },
        Button{.button = SDL_GAMEPAD_BUTTON_EAST, .control = Control::BACK},
        Button{.button = SDL_GAMEPAD_BUTTON_NORTH, .control = Control::BACK},
        Button{
            .button = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
            .control = Control::BACK,
        },
        Button{.button = SDL_GAMEPAD_BUTTON_BACK, .control = Control::BACK},
    };

    Control StartFor(bool canPause) {
      return canPause ? Control::BACK : Control::BUTTON;
    }

  }  // namespace

  void Gamepads::HandleEvent(const SDL_Event& event) {
    switch (event.type) {
      case SDL_EVENT_GAMEPAD_ADDED:
        pads[event.gdevice.which].gamepad.reset(
            SDL_OpenGamepad(event.gdevice.which));
        break;
      case SDL_EVENT_GAMEPAD_REMOVED:
        // With everything it held down.
        pads.erase(event.gdevice.which);
        break;
      case SDL_EVENT_WINDOW_FOCUS_LOST:
        // What is let go from now on is not reported.
        for (auto& [id, pad] : pads) {
          pad.buttons.reset();
          pad.leaning = {};
        }
        tapped = {};
        isStartTapped = false;
        break;
      case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
      case SDL_EVENT_GAMEPAD_BUTTON_UP:
        Press(pads[event.gbutton.which], event.gbutton);
        break;
      case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        Lean(pads[event.gaxis.which], event.gaxis);
        break;
      default:
        break;
    }
  }

  void Gamepads::Press(Pad& pad, const SDL_GamepadButtonEvent& button) {
    const auto index = static_cast<std::size_t>(button.button);
    if (index >= pad.buttons.size()) {
      return;
    }
    pad.buttons.set(index, button.down);
    if (!button.down) {
      return;
    }
    isStartTapped = isStartTapped || button.button == SDL_GAMEPAD_BUTTON_START;
    const auto* const found = std::ranges::find(
        BUTTONS, static_cast<int>(button.button),
        [](const Button& known) -> int { return known.button; });
    if (found != BUTTONS.end()) {
      tapped.Add(found->control);
    }
  }

  void Gamepads::Lean(Pad& pad, const SDL_GamepadAxisEvent& axis) {
    // Past half way, as in the original.
    constexpr int FAR = SDL_JOYSTICK_AXIS_MAX / 2;
    const auto set = [&](Control control, bool isHeld) {
      const bool wasHeld = pad.leaning.Has(control);
      if (isHeld && !wasHeld) {
        tapped.Add(control);
      }
      pad.leaning.Set(control, isHeld);
    };
    switch (axis.axis) {
      case SDL_GAMEPAD_AXIS_LEFTX:
        set(Control::LEFT, axis.value < -FAR);
        set(Control::RIGHT, axis.value > FAR);
        break;
      case SDL_GAMEPAD_AXIS_LEFTY:
        set(Control::UP, axis.value < -FAR);
        set(Control::DOWN, axis.value > FAR);
        break;
      case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
        set(Control::BUTTON, axis.value > FAR);
        break;
      default:
        break;
    }
  }

  ControlSet Gamepads::TakeControls(bool canPause) {
    ControlSet controls = tapped;
    tapped = {};
    if (isStartTapped) {
      controls.Add(StartFor(canPause));
      isStartTapped = false;
    }
    for (const auto& [id, pad] : pads) {
      controls.Add(pad.leaning);
      for (const Button& button : BUTTONS) {
        if (pad.buttons.test(static_cast<std::size_t>(button.button))) {
          controls.Add(button.control);
        }
      }
      if (pad.buttons.test(SDL_GAMEPAD_BUTTON_START)) {
        controls.Add(StartFor(canPause));
      }
    }
    return controls;
  }

}  // namespace ace::platform
