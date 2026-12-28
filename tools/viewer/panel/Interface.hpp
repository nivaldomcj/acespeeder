#pragma once

#include "render/gpu/Gpu.hpp"

#include <SDL3/SDL.h>

namespace ace::viewer {

  // Dear ImGui in a window: takes its events and draws over its pictures.
  // ImGui itself is there only once, so there is one of these at a time, and
  // all it does needs that one to be there. The Gpu and the window must outlive
  // it.
  class Interface {
  public:
    Interface(const render::Gpu& gpu, const render::GpuWindow& window);
    ~Interface();
    Interface(const Interface&) = delete;
    Interface& operator=(const Interface&) = delete;
    Interface(Interface&&) = delete;
    Interface& operator=(Interface&&) = delete;

    // Returns whether the event was meant for the panel, and for nothing
    // behind it.
    static bool Take(const SDL_Event& event);
    // The same for the keys that are held down.
    [[nodiscard]] static bool TakesKeys();

    // Everything the panel shows is drawn between these two, for every
    // picture anew.
    static void Begin();
    static void End();

    // Draws it over what is in a window's picture, which has a target. No
    // pass may be under way.
    static void DrawOver(const render::WindowPicture& picture);
  };

}  // namespace ace::viewer
