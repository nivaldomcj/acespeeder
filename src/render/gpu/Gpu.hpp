#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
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

  // What a graphics processor should be like. It is done without what there
  // isn't.
  struct GpuWishes {
    // The low-power one where a computer has two.
    bool prefersLowPower = false;
    // One that keeps textures sharp at a flat angle; some phones have none.
    bool isAnisotropic = true;
  };

  // The connection to the graphics processor. SDL's video must be running.
  class Gpu {
  public:
    // Throws RenderError when there is no graphics system we can use.
    explicit Gpu(const GpuWishes& wishes = {});

    [[nodiscard]] SDL_GPUDevice* Device() const;
    [[nodiscard]] bool HasAnisotropy() const;

  private:
    struct Destroy {
      void operator()(SDL_GPUDevice* handle) const;
    };
    std::unique_ptr<SDL_GPUDevice, Destroy> device;
    bool hasAnisotropy = false;
  };

  // A picture for a window, to be drawn. It goes to the screen when this
  // does, drawn or not: SDL can't take it back.
  struct WindowPicture {
    struct Submit {
      void operator()(SDL_GPUCommandBuffer* handle) const;
    };
    std::unique_ptr<SDL_GPUCommandBuffer, Submit> commands;
    // None while the window is minimized. It is as large as the window was
    // when it was waited for, so one picture is stretched after a resize.
    SDL_GPUTexture* target = nullptr;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
  };

  // In pixels.
  struct PictureSize {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
  };

  // A window the graphics processor draws into. The Gpu must outlive it.
  class GpuWindow {
  public:
    // The size is the window's when it is not in fullscreen or maximized,
    // which flags can have it start as.
    GpuWindow(const Gpu& gpu, const char* title, int width, int height,
              SDL_WindowFlags flags = 0);

    [[nodiscard]] SDL_Window* Handle() const;
    [[nodiscard]] SDL_GPUTextureFormat ColorFormat() const;

    // How large the next picture will be: as the one waited for, or else as
    // the window.
    [[nodiscard]] PictureSize NextPictureSize() const;

    // Waits until the screen can take another picture. Throws RenderError.
    void WaitForPicture();
    // The one waited for; waits now if there is none.
    [[nodiscard]] WindowPicture TakePicture();

  private:
    struct Destroy {
      void operator()(SDL_Window* handle) const;
    };
    struct Release {
      SDL_GPUDevice* device = nullptr;
      void operator()(SDL_Window* handle) const;
    };

    // Destroyed in reverse order: the next picture first, then the claim,
    // then the window.
    std::unique_ptr<SDL_Window, Destroy> window;
    std::unique_ptr<SDL_Window, Release> claim;
    WindowPicture next;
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
