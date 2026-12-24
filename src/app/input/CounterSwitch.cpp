#include "app/input/CounterSwitch.hpp"

#include "platform/input/Keyboard.hpp"
#include "platform/system/Device.hpp"

namespace ace::app {

  bool CounterSwitch::HandleEvent(const SDL_Event& event,
                                  const platform::Touches& touches) {
    const bool isSelect = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
                          event.gbutton.button == SDL_GAMEPAD_BUTTON_BACK;
    if (isSelect || platform::IsCounterKey(event)) {
      isOn = !isOn;
      taps = 0;
      // The devices know that these do nothing in the game.
      return false;
    }
    switch (event.type) {
      case SDL_EVENT_FINGER_DOWN:
        if (finger || (!touches.IsInUpperLeft(event.tfinger) &&
                       !IsOnText(event.tfinger))) {
          return false;
        }
        finger = event.tfinger.fingerID;
        return Tap(event.tfinger.timestamp);
      case SDL_EVENT_FINGER_UP:
      case SDL_EVENT_FINGER_CANCELED:
        if (finger == event.tfinger.fingerID) {
          finger.reset();
        }
        return false;
      case SDL_EVENT_WINDOW_FOCUS_LOST:
      case SDL_EVENT_WILL_ENTER_BACKGROUND:
        // What is lifted from now on is not reported.
        finger.reset();
        return false;
      default:
        return false;
    }
  }

  void CounterSwitch::SetText(const render::Rectangle& place) {
    text = place;
  }

  bool CounterSwitch::IsOn() const {
    return isOn;
  }

  bool CounterSwitch::IsOnText(const SDL_TouchFingerEvent& touch) const {
    return isOn && platform::IsOnScreen(touch.touchID) &&
           touch.x <= text.right && touch.y <= text.bottom;
  }

  bool CounterSwitch::Tap(std::uint64_t now) {
    if (isOn) {
      isOn = false;
      taps = 0;
      return true;
    }
    constexpr int ENOUGH = 4;
    // From one to the next.
    constexpr std::uint64_t PATIENCE = SDL_MS_TO_NS(500);
    taps = now - lastTap <= PATIENCE ? taps + 1 : 1;
    lastTap = now;
    if (taps == ENOUGH) {
      isOn = true;
      taps = 0;
    }
    return false;
  }

}  // namespace ace::app
