#pragma once

#include "platform/input/Touches.hpp"
#include "render/gpu/Scene.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <optional>

namespace ace::app {

  // Shows and hides the counter of pictures, which is there for who works on
  // the game: Ctrl and D, a gamepad's Select, or four quick taps in the upper
  // left corner. Each of the first two hides it again, and so does a single
  // tap there. It is hidden at every start, and no setting keeps it.
  class CounterSwitch {
  public:
    // Returns whether the event was for the counter alone: nothing else may
    // take it. The taps that show it still do what the corner does, as nobody
    // knows yet what they will become.
    bool HandleEvent(const SDL_Event& event, const platform::Touches& touches);

    // The window's corner that the counter's text takes, as parts of the
    // window: on a large screen it is wider than a button's, and a tap on it
    // hides the counter too.
    void SetText(const render::Rectangle& place);

    [[nodiscard]] bool IsOn() const;

  private:
    [[nodiscard]] bool IsOnText(const SDL_TouchFingerEvent& touch) const;
    bool Tap(std::uint64_t now);

    bool isOn = false;
    render::Rectangle text;
    // The one in the corner. Others that come down beside it are no taps.
    std::optional<SDL_FingerID> finger;
    // Those that have followed each other quickly, and when the last came, in
    // nanoseconds.
    int taps = 0;
    std::uint64_t lastTap = 0;
  };

}  // namespace ace::app
