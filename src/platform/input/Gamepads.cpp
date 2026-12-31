#include "platform/input/Gamepads.hpp"

#include "platform/system/Device.hpp"

#include <algorithm>
#include <array>
#include <string_view>
#include <utility>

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
        Button{
            .button = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
            .control = Control::BACK,
        },
    };

    Control StartFor(const Gamepads::Use& use) {
      return use.canPause ? Control::BACK : Control::BUTTON;
    }

    // Two of the same kind have two numbers. None if it doesn't tell.
    std::string_view NumberOf(SDL_Gamepad* gamepad) {
      const char* const number = SDL_GetGamepadSerial(gamepad);
      return number == nullptr ? "" : number;
    }

  }  // namespace

  void Gamepads::HandleEvent(const SDL_Event& event) {
    switch (event.type) {
      case SDL_EVENT_GAMEPAD_ADDED:
        // Even the one that was lost counts only once it is used: another
        // could have come.
        pads[event.gdevice.which].gamepad.reset(
            SDL_OpenGamepad(event.gdevice.which));
        break;
      case SDL_EVENT_GAMEPAD_REMOVED:
        Remove(event.gdevice.which);
        break;
      case SDL_EVENT_KEY_DOWN:
      case SDL_EVENT_FINGER_DOWN:
        if (IsKeyPress(event) || (event.type == SDL_EVENT_FINGER_DOWN &&
                                  IsOnScreen(event.tfinger.touchID))) {
          Take(std::nullopt);
        }
        break;
      case SDL_EVENT_WINDOW_FOCUS_LOST:
        // What is let go from now on is not reported.
        for (auto& [id, pad] : pads) {
          pad.buttons.reset();
          pad.leaning = {};
        }
        tapped = {};
        isStartTapped = false;
        isYTapped = false;
        break;
      case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
      case SDL_EVENT_GAMEPAD_BUTTON_UP:
        Press(event.gbutton);
        break;
      case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        Lean(event.gaxis);
        break;
      default:
        break;
    }
  }

  void Gamepads::Remove(SDL_JoystickID id) {
    if (inUse == id) {
      // Plugged in while it is used by Bluetooth, a gamepad is there twice
      // for some seconds.
      const std::optional<SDL_JoystickID> twin = TwinOf(id);
      Take(twin);
      isLost = !twin;
    }
    // With everything it held down.
    pads.erase(id);
  }

  void Gamepads::Take(std::optional<SDL_JoystickID> id) {
    inUse = id;
    isLost = false;
  }

  std::optional<SDL_JoystickID> Gamepads::TwinOf(SDL_JoystickID id) const {
    const auto found = pads.find(id);
    const std::string_view number =
        found == pads.end() ? "" : NumberOf(found->second.gamepad.get());
    if (number.empty()) {
      return std::nullopt;
    }
    const auto twin = std::ranges::find_if(pads, [&](const auto& other) {
      return other.first != id &&
             NumberOf(other.second.gamepad.get()) == number;
    });
    return twin == pads.end() ? std::nullopt : std::optional(twin->first);
  }

  void Gamepads::Press(const SDL_GamepadButtonEvent& button) {
    Pad& pad = pads[button.which];
    const auto index = static_cast<std::size_t>(button.button);
    if (index >= pad.buttons.size()) {
      return;
    }
    pad.buttons.set(index, button.down);
    if (!button.down) {
      return;
    }
    Take(button.which);
    isStartTapped = isStartTapped || button.button == SDL_GAMEPAD_BUTTON_START;
    isYTapped = isYTapped || button.button == SDL_GAMEPAD_BUTTON_NORTH;
    const auto* const found = std::ranges::find(
        BUTTONS, static_cast<int>(button.button),
        [](const Button& known) -> int { return known.button; });
    if (found != BUTTONS.end()) {
      tapped.Add(found->control);
    }
  }

  void Gamepads::Lean(const SDL_GamepadAxisEvent& axis) {
    // Past half way, as in the original. It lets go a little later than it
    // takes hold: a thumb that trembles there would count twice otherwise.
    constexpr int FAR = SDL_JOYSTICK_AXIS_MAX / 2;
    constexpr int SLACK = SDL_JOYSTICK_AXIS_MAX / 16;
    Pad& pad = pads[axis.which];
    const auto set = [&](Control control, int value) {
      const bool wasHeld = pad.leaning.Has(control);
      const bool isHeld = value > (wasHeld ? FAR - SLACK : FAR);
      if (isHeld && !wasHeld) {
        tapped.Add(control);
        Take(axis.which);
      }
      pad.leaning.Set(control, isHeld);
    };
    switch (axis.axis) {
      case SDL_GAMEPAD_AXIS_LEFTX:
        set(Control::LEFT, -axis.value);
        set(Control::RIGHT, axis.value);
        break;
      case SDL_GAMEPAD_AXIS_LEFTY:
        set(Control::UP, -axis.value);
        set(Control::DOWN, axis.value);
        break;
      case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
        set(Control::BRAKE, axis.value);
        break;
      case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
        set(Control::BUTTON, axis.value);
        break;
      default:
        break;
    }
  }

  ControlSet Gamepads::TakeControls(const Use& use) {
    ControlSet controls = tapped;
    tapped = {};
    if (std::exchange(isStartTapped, false)) {
      controls.Add(StartFor(use));
    }
    // Held down it does no more: each view is followed by the next.
    if (std::exchange(isYTapped, false)) {
      controls.Add(use.nextView.value_or(Control::BACK));
    }
    // Until a race begins it waits: the fly-by needs no gamepad.
    if (use.isRacing && std::exchange(isLost, false)) {
      controls.Add(Control::BACK);
    }
    for (const auto& [id, pad] : pads) {
      ControlSet held = pad.leaning;
      for (const Button& button : BUTTONS) {
        if (pad.buttons.test(static_cast<std::size_t>(button.button))) {
          held.Add(button.control);
        }
      }
      if (pad.buttons.test(SDL_GAMEPAD_BUTTON_START)) {
        held.Add(StartFor(use));
      }
      // Not while it steers: a thumb that does sinks below the middle easily.
      // A tap between two ticks is too short to brake.
      if (use.isRacing && held.Has(Control::DOWN) && !held.Has(Control::LEFT) &&
          !held.Has(Control::RIGHT)) {
        held.Add(Control::BRAKE);
      }
      controls.Add(held);
    }
    return controls;
  }

  void Gamepads::Vibrate(const game::Motors& motors) {
    if (vibrating && vibrating != inUse) {
      Run(*vibrating, {});
      vibrating.reset();
    }
    if (!inUse) {
      return;
    }
    const bool isStill = motors == game::Motors{};
    if (!isStill || vibrating) {
      Run(*inUse, motors);
    }
    vibrating = isStill ? std::nullopt : inUse;
  }

  void Gamepads::Run(SDL_JoystickID id, const game::Motors& motors) {
    // Three ticks: it holds from one to the next also when they come late.
    constexpr Uint32 LONGEST_MS = 100;
    const auto speedOf = [](float part) {
      return static_cast<Uint16>(std::clamp(part, 0.0f, 1.0f) * SDL_MAX_UINT16);
    };
    const auto found = pads.find(id);
    if (found != pads.end()) {
      // One without motors says so, and that is all.
      SDL_RumbleGamepad(found->second.gamepad.get(), speedOf(motors.strong),
                        speedOf(motors.light), LONGEST_MS);
    }
  }

}  // namespace ace::platform
