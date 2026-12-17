#include "app/App.hpp"

#include "assets/DataError.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>

namespace ace::app {

  namespace {

    constexpr int WINDOW_WIDTH = 640;
    constexpr int WINDOW_HEIGHT = 480;

    // The original's tick rate is unknown until Phase 1 finds it; 60 per
    // second until then.
    constexpr std::chrono::nanoseconds TICK_LENGTH{16'666'667};
    constexpr int MAX_TICKS_PER_FRAME = 5;

#ifdef NDEBUG
    constexpr bool GPU_DEBUG = false;
#else
    constexpr bool GPU_DEBUG = true;
#endif

    // A slow colour cycle driven by the game's ticks, not by frames, so it
    // takes the same time on any display. Placeholder until there is a game
    // to draw.
    SDL_FColor ClearColor(std::uint64_t ticks) {
      constexpr std::uint64_t CYCLE_TICKS = 240;
      const float phase = static_cast<float>(ticks % CYCLE_TICKS) /
                          static_cast<float>(CYCLE_TICKS);
      return SDL_FColor{
          .r = 0.1f + 0.3f * phase,
          .g = 0.1f,
          .b = 0.4f - 0.3f * phase,
          .a = 1.0f,
      };
    }

  }  // namespace

  void App::DestroyWindow::operator()(SDL_Window* handle) const {
    SDL_DestroyWindow(handle);
  }

  void App::DestroyDevice::operator()(SDL_GPUDevice* handle) const {
    SDL_DestroyGPUDevice(handle);
  }

  void App::ReleaseWindow::operator()(SDL_Window* handle) const {
    SDL_ReleaseWindowFromGPUDevice(device, handle);
  }

  App::App() : timestep(TICK_LENGTH, MAX_TICKS_PER_FRAME) {}

  // The data folder is next to the program; on iOS, inside the app.
  bool App::OpenData() {
    const char* const base = SDL_GetBasePath();
    if (base == nullptr) {
      return false;
    }
    try {
      // SDL's paths are UTF-8 everywhere; a plain string would be read in
      // the system's own encoding on Windows.
      const std::string folder = std::string(base) + "data";
      data.emplace(
          std::filesystem::path(std::u8string(folder.begin(), folder.end())));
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
    window.reset(
        SDL_CreateWindow("AceSpeeder", WINDOW_WIDTH, WINDOW_HEIGHT,
                         SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY));
    if (!window) {
      SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
      return false;
    }
    device.reset(SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL |
                                         SDL_GPU_SHADERFORMAT_SPIRV |
                                         SDL_GPU_SHADERFORMAT_DXIL,
                                     GPU_DEBUG, nullptr));
    if (!device) {
      SDL_Log("SDL_CreateGPUDevice failed: %s", SDL_GetError());
      return false;
    }
    if (!SDL_ClaimWindowForGPUDevice(device.get(), window.get())) {
      SDL_Log("SDL_ClaimWindowForGPUDevice failed: %s", SDL_GetError());
      return false;
    }
    claimedWindow = std::unique_ptr<SDL_Window, ReleaseWindow>(
        window.get(), ReleaseWindow{device.get()});
    SDL_Log("GPU driver: %s", SDL_GetGPUDeviceDriver(device.get()));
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
    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(device.get());
    if (commands == nullptr) {
      SDL_Log("SDL_AcquireGPUCommandBuffer failed: %s", SDL_GetError());
      return;
    }
    SDL_GPUTexture* swapchain = nullptr;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(commands, window.get(),
                                               &swapchain, nullptr, nullptr)) {
      SDL_Log("SDL_WaitAndAcquireGPUSwapchainTexture failed: %s",
              SDL_GetError());
      SDL_CancelGPUCommandBuffer(commands);
      return;
    }
    // No swapchain texture while the window is minimized: nothing to draw.
    if (swapchain != nullptr) {
      SDL_GPUColorTargetInfo target{};
      target.texture = swapchain;
      target.clear_color = ClearColor(ticks);
      target.load_op = SDL_GPU_LOADOP_CLEAR;
      target.store_op = SDL_GPU_STOREOP_STORE;
      SDL_GPURenderPass* pass =
          SDL_BeginGPURenderPass(commands, &target, 1, nullptr);
      SDL_EndGPURenderPass(pass);
    }
    if (!SDL_SubmitGPUCommandBuffer(commands)) {
      SDL_Log("SDL_SubmitGPUCommandBuffer failed: %s", SDL_GetError());
    }
  }

}  // namespace ace::app
