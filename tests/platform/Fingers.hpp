#pragma once

#include "platform/input/TouchLayout.hpp"
#include "platform/input/Touches.hpp"

#include <SDL3/SDL.h>

namespace ace::tests {

  // An iPhone on its side: the camera on the left, the system's bar below.
  constexpr platform::WindowShape PHONE{
      .width = 874.0f,
      .height = 402.0f,
      .left = 62.0f,
      .right = 62.0f,
      .bottom = 21.0f,
  };
  constexpr float PICTURE = 4.0f / 3.0f;

  // Fingers on a window, as SDL tells of them.
  class Fingers {
  public:
    explicit Fingers(platform::Touches& touches,
                     const platform::WindowShape& window = PHONE)
        : touches(&touches), window(window) {
      touches.SetWindow(window, PICTURE);
    }

    void Down(SDL_FingerID finger, float x, float y) {
      Send(SDL_EVENT_FINGER_DOWN, finger, x, y);
    }
    void Move(SDL_FingerID finger, float x, float y) {
      Send(SDL_EVENT_FINGER_MOTION, finger, x, y);
    }
    void Up(SDL_FingerID finger, float x, float y) {
      Send(SDL_EVENT_FINGER_UP, finger, x, y);
    }
    void Cancel(SDL_FingerID finger, float x, float y) {
      Send(SDL_EVENT_FINGER_CANCELED, finger, x, y);
    }

    void DownOn(SDL_FingerID finger, const platform::ButtonPlace& place) {
      Down(finger, place.left + place.size / 2, place.top + place.size / 2);
    }
    void UpOn(SDL_FingerID finger, const platform::ButtonPlace& place) {
      Up(finger, place.left + place.size / 2, place.top + place.size / 2);
    }

    // In the middle of the window, between two ticks.
    void Tap() {
      Down(TAPPING, window.width / 2, window.height / 2);
      Up(TAPPING, window.width / 2, window.height / 2);
    }
    void TapAt(float x, float y) {
      Down(TAPPING, x, y);
      Up(TAPPING, x, y);
    }
    void Flick(float x, float y) {
      Down(TAPPING, window.width / 2, window.height / 2);
      Move(TAPPING, window.width / 2 + x, window.height / 2 + y);
      Up(TAPPING, window.width / 2 + x, window.height / 2 + y);
    }

  private:
    static constexpr SDL_FingerID TAPPING = 99;

    void Send(SDL_EventType type, SDL_FingerID finger, float x, float y) {
      SDL_Event event{};
      event.type = type;
      // The one touch device SDL knows without a window.
      event.tfinger.touchID = SDL_MOUSE_TOUCHID;
      event.tfinger.fingerID = finger;
      event.tfinger.x = x / window.width;
      event.tfinger.y = y / window.height;
      touches->HandleEvent(event);
    }

    platform::Touches* touches;
    platform::WindowShape window;
  };

}  // namespace ace::tests
