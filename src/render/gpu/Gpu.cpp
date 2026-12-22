#include "render/gpu/Gpu.hpp"

#include <utility>

#ifdef SDL_PLATFORM_ANDROID
#include <android/choreographer.h>
#include <android/looper.h>
#endif

namespace ace::render {

  namespace {

#ifdef NDEBUG
    constexpr bool GPU_DEBUG = false;
#else
    constexpr bool GPU_DEBUG = true;
#endif

    SDL_GPUDevice* OpenDevice(bool prefersLowPower) {
      const SDL_PropertiesID wishes = SDL_CreateProperties();
      // SDL takes Direct3D 12 before Vulkan where a system has both.
      for (const char* const wish : {
               SDL_PROP_GPU_DEVICE_CREATE_SHADERS_MSL_BOOLEAN,
               SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN,
               SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN,
           }) {
        SDL_SetBooleanProperty(wishes, wish, true);
      }
      // We use none of these, and older phones lack some.
      for (
          const char* const wish : {
              SDL_PROP_GPU_DEVICE_CREATE_FEATURE_CLIP_DISTANCE_BOOLEAN,
              SDL_PROP_GPU_DEVICE_CREATE_FEATURE_DEPTH_CLAMPING_BOOLEAN,
              SDL_PROP_GPU_DEVICE_CREATE_FEATURE_INDIRECT_DRAW_FIRST_INSTANCE_BOOLEAN,
              SDL_PROP_GPU_DEVICE_CREATE_FEATURE_ANISOTROPY_BOOLEAN,
          }) {
        SDL_SetBooleanProperty(wishes, wish, false);
      }
      SDL_SetBooleanProperty(
          wishes, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, GPU_DEBUG);
      SDL_SetBooleanProperty(wishes,
                             SDL_PROP_GPU_DEVICE_CREATE_PREFERLOWPOWER_BOOLEAN,
                             prefersLowPower);
      SDL_GPUDevice* const device = SDL_CreateGPUDeviceWithProperties(wishes);
      SDL_DestroyProperties(wishes);
      return device;
    }

#ifdef SDL_PLATFORM_ANDROID
    // Waits until the screen takes its next step. A picture begun then is the
    // only one on its way: without this one always waits behind another.
    void WaitForScreenStep() {
      static bool isAwaited = false;
      ALooper_prepare(0);
      if (!isAwaited) {
        isAwaited = true;
        AChoreographer_postFrameCallback64(
            AChoreographer_getInstance(),
            [](std::int64_t /*time*/, void* /*data*/) { isAwaited = false; },
            nullptr);
      }
      // A dark screen takes none.
      constexpr int LONGEST = 100;
      const std::uint64_t start = SDL_GetTicks();
      while (isAwaited && SDL_GetTicks() - start < LONGEST) {
        ALooper_pollOnce(LONGEST, nullptr, nullptr, nullptr);
      }
    }
#endif

  }  // namespace

  void Gpu::Destroy::operator()(SDL_GPUDevice* handle) const {
    SDL_DestroyGPUDevice(handle);
  }

  Gpu::Gpu(bool prefersLowPower) : device(OpenDevice(prefersLowPower)) {
    if (!device && prefersLowPower) {
      SDL_Log(
          "The low-power graphics processor can't be used (%s); the "
          "default one draws",
          SDL_GetError());
      device.reset(OpenDevice(false));
    }
    if (!device) {
      throw RenderError(
          "finding a graphics driver for Metal, Direct3D 12 or Vulkan");
    }
  }

  SDL_GPUDevice* Gpu::Device() const {
    return device.get();
  }

  void WindowPicture::Submit::operator()(SDL_GPUCommandBuffer* handle) const {
    SDL_SubmitGPUCommandBuffer(handle);
  }

  void GpuWindow::Destroy::operator()(SDL_Window* handle) const {
    SDL_DestroyWindow(handle);
  }

  void GpuWindow::Release::operator()(SDL_Window* handle) const {
    SDL_ReleaseWindowFromGPUDevice(device, handle);
  }

  GpuWindow::GpuWindow(const Gpu& gpu, const char* title, int width, int height,
                       SDL_WindowFlags flags)
      : window(SDL_CreateWindow(
            title, width, height,
            SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | flags)),
        claim(nullptr, Release{gpu.Device()}) {
    if (!window) {
      throw RenderError("SDL_CreateWindow");
    }
    if (!SDL_ClaimWindowForGPUDevice(gpu.Device(), window.get())) {
      throw RenderError("SDL_ClaimWindowForGPUDevice");
    }
    claim.reset(window.get());
  }

  SDL_Window* GpuWindow::Handle() const {
    return window.get();
  }

  SDL_GPUTextureFormat GpuWindow::ColorFormat() const {
    return SDL_GetGPUSwapchainTextureFormat(claim.get_deleter().device,
                                            window.get());
  }

  PictureSize GpuWindow::NextPictureSize() const {
    if (next.target != nullptr) {
      return {.width = next.width, .height = next.height};
    }
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(window.get(), &width, &height);
    return {
        .width = static_cast<std::uint32_t>(width),
        .height = static_cast<std::uint32_t>(height),
    };
  }

  void GpuWindow::WaitForPicture() {
#ifdef SDL_PLATFORM_ANDROID
    WaitForScreenStep();
#endif
    next.commands.reset(
        SDL_AcquireGPUCommandBuffer(claim.get_deleter().device));
    if (!next.commands) {
      throw RenderError("SDL_AcquireGPUCommandBuffer");
    }
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(next.commands.get(),
                                               window.get(), &next.target,
                                               &next.width, &next.height)) {
      const RenderError error("SDL_WaitAndAcquireGPUSwapchainTexture");
      next = {};
      throw error;
    }
  }

  WindowPicture GpuWindow::TakePicture() {
    if (next.target == nullptr) {
      WaitForPicture();
    }
    return std::exchange(next, {});
  }

}  // namespace ace::render
