#include "platform/input/Touches.hpp"

#include "platform/system/Device.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace ace::platform {

  namespace {

    using game::Control;
    using game::ControlSet;

    // Larger than the button that is seen there.
    constexpr float CORNER_REACH = 24.0f;

    // Whether the player has turned to a keyboard or a gamepad.
    bool IsOtherDevice(const SDL_Event& event) {
      return IsKeyPress(event) || event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
             (event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION &&
              std::abs(static_cast<int>(event.gaxis.value)) >
                  SDL_JOYSTICK_AXIS_MAX / 2);
    }

  }  // namespace

  Touches::Touches(bool isFirst) : isInUse(isFirst) {}

  void Touches::SetWindow(const WindowShape& newShape, float newAspect) {
    if (newShape == shape && newAspect == aspect) {
      return;
    }
    shape = newShape;
    aspect = newAspect;
    layout = LayOutButtons(shape, aspect);
    // The fingers are somewhere else now.
    SpendAll();
  }

  void Touches::HandleEvent(const SDL_Event& event) {
    if (IsOtherDevice(event)) {
      isInUse = false;
      return;
    }
    if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST ||
        event.type == SDL_EVENT_WILL_ENTER_BACKGROUND) {
      // What is lifted from now on is not reported.
      fingers.clear();
      tapped = {};
      tapTicks = 0;
      return;
    }
    if (event.type < SDL_EVENT_FINGER_DOWN ||
        event.type > SDL_EVENT_FINGER_CANCELED ||
        !IsOnScreen(event.tfinger.touchID)) {
      return;
    }
    const Place place = PlaceOf(event.tfinger);
    if (event.type == SDL_EVENT_FINGER_DOWN) {
      isInUse = true;
      const Finger finger = Begin(place);
      fingers.insert_or_assign(event.tfinger.fingerID, finger);
      Press(finger);
      return;
    }
    const auto found = fingers.find(event.tfinger.fingerID);
    if (found == fingers.end()) {
      return;
    }
    Finger& finger = found->second;
    finger.now = place;
    Swipe(finger);
    if (event.type == SDL_EVENT_FINGER_UP) {
      Lift(finger);
    }
    if (event.type != SDL_EVENT_FINGER_MOTION) {
      fingers.erase(found);
    }
  }

  Touches::Place Touches::PlaceOf(const SDL_TouchFingerEvent& finger) const {
    return {.x = finger.x * shape.width, .y = finger.y * shape.height};
  }

  std::optional<Touches::Button> Touches::LeftCorner() const {
    if (use.isDriving) {
      return Button::VIEW;
    }
    return use.goesBack ? std::optional(Button::BACK) : std::nullopt;
  }

  std::optional<Touches::Button> Touches::RightCorner() const {
    return use.isDriving && use.canPause ? std::optional(Button::PAUSE)
                                         : std::nullopt;
  }

  bool Touches::IsInUpperLeft(const SDL_TouchFingerEvent& finger) const {
    const ButtonPlace& corner = layout.cornerLeft;
    const Place place = PlaceOf(finger);
    return shape.width > 0.0f && IsOnScreen(finger.touchID) &&
           place.x < corner.left + corner.size + CORNER_REACH &&
           place.y <= corner.top + corner.size + CORNER_REACH;
  }

  std::optional<Touches::Button> Touches::CornerAt(const Place& place) const {
    const ButtonPlace& left = layout.cornerLeft;
    const ButtonPlace& right = layout.cornerRight;
    if (place.y > left.top + left.size + CORNER_REACH) {
      return std::nullopt;
    }
    if (place.x < left.left + left.size + CORNER_REACH) {
      return LeftCorner();
    }
    return place.x > right.left - CORNER_REACH ? RightCorner() : std::nullopt;
  }

  Touches::Finger Touches::Begin(const Place& place) const {
    Finger finger{.now = place, .from = place};
    if (const std::optional<Button> corner = CornerAt(place)) {
      finger.part = Finger::Part::BUTTON;
      finger.button = *corner;
    } else if (!use.isDriving) {
      finger.part = Finger::Part::SWIPE;
    } else if (place.x < shape.width / 2.0f) {
      finger.part = Finger::Part::STEER;
    } else {
      finger.part = Finger::Part::BUTTON;
      finger.button = Button::PUSH;
    }
    return finger;
  }

  Control Touches::SteerOf(const Finger& finger) const {
    const float middle = (layout.steerLeft.left + layout.steerRight.left +
                          layout.steerRight.size) /
                         2.0f;
    return finger.now.x < middle ? Control::LEFT : Control::RIGHT;
  }

  // Counts even when the finger is gone again before the next tick.
  void Touches::Press(const Finger& finger) {
    if (finger.part == Finger::Part::STEER) {
      tapped.Add(SteerOf(finger));
    }
    if (finger.part != Finger::Part::BUTTON) {
      return;
    }
    switch (finger.button) {
      case Button::PUSH:
        tapped.Add(Control::BUTTON);
        break;
      case Button::VIEW:
        tapped.Add(use.nextView);
        break;
      case Button::PAUSE:
      case Button::BACK:
        tapped.Add(Control::BACK);
        break;
      default:
        break;
    }
  }

  void Touches::Swipe(Finger& finger) {
    // In points: more than a tap that slips.
    constexpr float FAR = 32.0f;
    if (finger.part != Finger::Part::SWIPE) {
      return;
    }
    const float x = finger.now.x - finger.from.x;
    const float y = finger.now.y - finger.from.y;
    if (std::max(std::abs(x), std::abs(y)) < FAR) {
      return;
    }
    const bool isSideways = std::abs(x) > std::abs(y);
    const Control sideways = x < 0.0f ? Control::LEFT : Control::RIGHT;
    const Control upright = y < 0.0f ? Control::UP : Control::DOWN;
    const Control direction = isSideways ? sideways : upright;
    // From here on it can turn around.
    finger.from = finger.now;
    if (direction != finger.direction) {
      finger.direction = direction;
      finger.heldTicks = 0;
      tapped.Add(direction);
    }
  }

  void Touches::Lift(const Finger& finger) {
    // The game over wants the button for two ticks.
    constexpr int TAP = 2;
    if (finger.part != Finger::Part::SWIPE || finger.direction) {
      return;
    }
    const Control side =
        finger.now.x < shape.width / 2.0f ? Control::LEFT : Control::RIGHT;
    if (use.answer && side != *use.answer) {
      tapped.Add(side);
    } else {
      tapTicks = TAP;
    }
  }

  void Touches::PlaceThumbs() {
    for (auto& [id, finger] : fingers) {
      const Finger thumb = Begin(finger.now);
      if (thumb.part == Finger::Part::STEER || thumb.button == Button::PUSH) {
        finger = thumb;
      }
    }
  }

  void Touches::SpendAll() {
    for (auto& [id, finger] : fingers) {
      finger.part = Finger::Part::SPENT;
    }
    tapped = {};
    tapTicks = 0;
  }

  void Touches::SetUse(const Use& newUse) {
    const bool isOtherUse = newUse.isDriving != use.isDriving;
    use = newUse;
    if (isOtherUse) {
      SpendAll();
      if (use.isDriving) {
        PlaceThumbs();
      }
    }
  }

  ControlSet Touches::TakeControls(const Use& newUse) {
    // Half a second, so that a slow swipe is still one step.
    constexpr int PATIENCE = 15;
    SetUse(newUse);
    ControlSet controls = tapped;
    tapped = {};
    if (tapTicks > 0) {
      controls.Add(Control::BUTTON);
      --tapTicks;
    }
    for (auto& [id, finger] : fingers) {
      if (finger.part == Finger::Part::STEER) {
        controls.Add(SteerOf(finger));
      } else if (finger.part == Finger::Part::BUTTON &&
                 finger.button == Button::PUSH) {
        controls.Add(Control::BUTTON);
      } else if (finger.part == Finger::Part::SWIPE && finger.direction &&
                 ++finger.heldTicks > PATIENCE) {
        controls.Add(*finger.direction);
      }
    }
    return controls;
  }

  bool Touches::IsInUse() const {
    return isInUse;
  }

  std::vector<Touches::Shown> Touches::ShownButtons() const {
    std::vector<Shown> shown;
    if (!isInUse) {
      return shown;
    }
    const auto show = [&](Button button, const ButtonPlace& place) {
      shown.push_back(
          {.button = button, .place = place, .isHeld = IsHeld(button)});
    };
    if (use.isDriving) {
      show(Button::STEER_LEFT, layout.steerLeft);
      show(Button::STEER_RIGHT, layout.steerRight);
      show(Button::PUSH, layout.push);
    }
    if (const std::optional<Button> left = LeftCorner()) {
      show(*left, layout.cornerLeft);
    }
    if (const std::optional<Button> right = RightCorner()) {
      show(*right, layout.cornerRight);
    }
    return shown;
  }

  bool Touches::IsHeld(Button button) const {
    return std::ranges::any_of(fingers, [&](const auto& touching) {
      const Finger& finger = touching.second;
      if (finger.part == Finger::Part::STEER) {
        return button == (SteerOf(finger) == Control::LEFT
                              ? Button::STEER_LEFT
                              : Button::STEER_RIGHT);
      }
      return finger.part == Finger::Part::BUTTON && finger.button == button;
    });
  }

  const TouchLayout& Touches::Layout() const {
    return layout;
  }

}  // namespace ace::platform
