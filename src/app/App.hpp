#pragma once

#include "game/FixedTimestep.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>

namespace ace::app {

  // The running application: its window, the GPU device that draws into it
  // and the clock that drives the game's fixed ticks. SDL calls it through
  // the callbacks in Main.cpp.
  class App {
  public:
    App();

    // Opens the window and the GPU device. Logs and returns false on
    // failure.
    bool Start();

    SDL_AppResult HandleEvent(const SDL_Event& event);

    // Runs the ticks due since the last frame, then draws one frame.
    SDL_AppResult Iterate();

  private:
    struct DestroyWindow {
      void operator()(SDL_Window* handle) const;
    };
    struct DestroyDevice {
      void operator()(SDL_GPUDevice* handle) const;
    };
    struct ReleaseWindow {
      SDL_GPUDevice* device = nullptr;
      void operator()(SDL_Window* handle) const;
    };

    void Draw();

    // Destroyed in reverse order: the window's claim is released first,
    // then the device, then the window.
    std::unique_ptr<SDL_Window, DestroyWindow> window;
    std::unique_ptr<SDL_GPUDevice, DestroyDevice> device;
    std::unique_ptr<SDL_Window, ReleaseWindow> claimedWindow;

    game::FixedTimestep timestep;
    std::uint64_t lastFrameNs = 0;
    std::uint64_t ticks = 0;
    // Set while iOS has the app inactive or in the background: no GPU work
    // is allowed then, and that time is not game time.
    bool inBackground = false;
  };

}  // namespace ace::app
