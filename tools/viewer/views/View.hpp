#pragma once

#include "render/gpu/Scene.hpp"

#include <SDL3/SDL.h>

#include <string>

namespace ace::viewer {

  // One of the kinds of thing the viewer can show.
  class View {
  public:
    View() = default;
    virtual ~View() = default;
    View(const View&) = delete;
    View& operator=(const View&) = delete;
    View(View&&) = delete;
    View& operator=(View&&) = delete;

    // What it shows now, for the window's title.
    [[nodiscard]] virtual std::string Title() const = 0;

    // Shows the next thing (1) or the one before (-1), around in a circle.
    virtual void Step(int by) = 0;

    virtual void HandleEvent(const SDL_Event& event) = 0;

    // Lets this much real time pass.
    virtual void Advance(float seconds) = 0;

    [[nodiscard]] virtual render::Scene MakeScene() = 0;
  };

}  // namespace ace::viewer
