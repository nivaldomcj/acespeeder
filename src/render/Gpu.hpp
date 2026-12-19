#pragma once

#include <SDL3/SDL.h>

#include <memory>
#include <stdexcept>
#include <string>

namespace ace::render {

  // The graphics system refused something. The message says what we were
  // doing and what SDL answered.
  class RenderError : public std::runtime_error {
  public:
    explicit RenderError(const std::string& what)
        : std::runtime_error(what + " failed: " + SDL_GetError()) {}
  };

  // The connection to the graphics processor. SDL's video must be running.
  class Gpu {
  public:
    // Throws RenderError when there is no graphics system we can use.
    Gpu();

    [[nodiscard]] SDL_GPUDevice* Device() const;

  private:
    struct Destroy {
      void operator()(SDL_GPUDevice* handle) const;
    };
    std::unique_ptr<SDL_GPUDevice, Destroy> device;
  };

  // A window the graphics processor draws into. The Gpu must outlive it.
  class GpuWindow {
  public:
    // The size is the window's when it is not in fullscreen.
    GpuWindow(const Gpu& gpu, const char* title, int width, int height,
              bool isFullscreen = false);

    [[nodiscard]] SDL_Window* Handle() const;
    [[nodiscard]] SDL_GPUTextureFormat ColorFormat() const;

  private:
    struct Destroy {
      void operator()(SDL_Window* handle) const;
    };
    struct Release {
      SDL_GPUDevice* device = nullptr;
      void operator()(SDL_Window* handle) const;
    };

    // Destroyed in reverse order: the claim first, then the window.
    std::unique_ptr<SDL_Window, Destroy> window;
    std::unique_ptr<SDL_Window, Release> claim;
  };

  // Releases something made on a device with the SDL function for its kind.
  template <auto RELEASE>
  struct ReleaseOnDevice {
    SDL_GPUDevice* device = nullptr;
    void operator()(auto* handle) const {
      RELEASE(device, handle);
    }
  };

  using GpuTexture =
      std::unique_ptr<SDL_GPUTexture, ReleaseOnDevice<SDL_ReleaseGPUTexture>>;
  using GpuBuffer =
      std::unique_ptr<SDL_GPUBuffer, ReleaseOnDevice<SDL_ReleaseGPUBuffer>>;
  using GpuTransferBuffer =
      std::unique_ptr<SDL_GPUTransferBuffer,
                      ReleaseOnDevice<SDL_ReleaseGPUTransferBuffer>>;
  using GpuSampler =
      std::unique_ptr<SDL_GPUSampler, ReleaseOnDevice<SDL_ReleaseGPUSampler>>;
  using GpuShader =
      std::unique_ptr<SDL_GPUShader, ReleaseOnDevice<SDL_ReleaseGPUShader>>;
  using GpuPipeline =
      std::unique_ptr<SDL_GPUGraphicsPipeline,
                      ReleaseOnDevice<SDL_ReleaseGPUGraphicsPipeline>>;
  using GpuFence =
      std::unique_ptr<SDL_GPUFence, ReleaseOnDevice<SDL_ReleaseGPUFence>>;

}  // namespace ace::render
