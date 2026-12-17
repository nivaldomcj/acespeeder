#include "app/App.hpp"

#include "assets/DataError.hpp"
#include "platform/DataPlace.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>

namespace ace::app {

  namespace {

    constexpr int WINDOW_WIDTH = 640;
    constexpr int WINDOW_HEIGHT = 480;

    // The original's tick rate is unknown until Phase 1 finds it; 60 per
    // second until then.
    constexpr std::chrono::nanoseconds TICK_LENGTH{16'666'667};
    constexpr int MAX_TICKS_PER_FRAME = 5;

    // A slow colour cycle driven by the game's ticks, not by frames, so it
    // takes the same time on any display. Placeholder until there is a game
    // to draw.
    render::Color BackgroundColor(std::uint64_t ticks) {
      constexpr std::uint64_t CYCLE_TICKS = 240;
      const float phase = static_cast<float>(ticks % CYCLE_TICKS) /
                          static_cast<float>(CYCLE_TICKS);
      return {
          .red = 0.1f + 0.3f * phase,
          .green = 0.1f,
          .blue = 0.4f - 0.3f * phase,
      };
    }

  }  // namespace

  App::App() : timestep(TICK_LENGTH, MAX_TICKS_PER_FRAME) {}

  bool App::OpenData() {
    const std::optional<std::filesystem::path> place = platform::DataPlace();
    if (!place) {
      return false;
    }
    try {
      data.emplace(*place);
    } catch (const assets::DataError& error) {
      SDL_SetError("AceSpeeder cannot start: %s.", error.what());
      return false;
    }
    return true;
  }

  bool App::Start() {
    if (!OpenData()) {
      SDL_Log("%s", SDL_GetError());
      return false;
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) {
      SDL_Log("SDL_Init failed: %s", SDL_GetError());
      return false;
    }
    try {
      gpu.emplace();
      window.emplace(*gpu, "AceSpeeder", WINDOW_WIDTH, WINDOW_HEIGHT);
      renderer.emplace(*gpu, window->ColorFormat());
    } catch (const render::RenderError& error) {
      SDL_Log("%s", error.what());
      SDL_SetError("%s", error.what());
      return false;
    }
    SDL_Log("GPU driver: %s", SDL_GetGPUDeviceDriver(gpu->Device()));
    lastFrameNs = SDL_GetTicksNS();
    return true;
  }

  SDL_AppResult App::HandleEvent(const SDL_Event& event) {
    switch (event.type) {
      case SDL_EVENT_QUIT:
        return SDL_APP_SUCCESS;
      case SDL_EVENT_WILL_ENTER_BACKGROUND:
        inBackground = true;
        break;
      case SDL_EVENT_DID_ENTER_FOREGROUND:
        // The time spent in the background is not game time.
        inBackground = false;
        timestep.Reset();
        lastFrameNs = SDL_GetTicksNS();
        break;
      default:
        break;
    }
    return SDL_APP_CONTINUE;
  }

  SDL_AppResult App::Iterate() {
    const std::uint64_t now = SDL_GetTicksNS();
    const std::chrono::nanoseconds frameTime{
        static_cast<std::int64_t>(now - lastFrameNs)};
    lastFrameNs = now;
    // iOS keeps calling while the app is inactive (Control Center, a call):
    // the game waits and nothing is drawn.
    if (inBackground) {
      return SDL_APP_CONTINUE;
    }
    ticks += static_cast<std::uint64_t>(timestep.Advance(frameTime));
    Draw();
    return SDL_APP_CONTINUE;
  }

  void App::Draw() {
    if (!renderer || !window) {
      return;
    }
    const render::Scene scene{.background = BackgroundColor(ticks)};
    try {
      renderer->DrawTo(*window, scene);
    } catch (const render::RenderError& error) {
      SDL_Log("%s", error.what());
    }
  }

}  // namespace ace::app
