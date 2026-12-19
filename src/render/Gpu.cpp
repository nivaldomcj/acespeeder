#include "render/Gpu.hpp"

namespace ace::render {

  namespace {

#ifdef NDEBUG
    constexpr bool GPU_DEBUG = false;
#else
    constexpr bool GPU_DEBUG = true;
#endif

  }  // namespace

  void Gpu::Destroy::operator()(SDL_GPUDevice* handle) const {
    SDL_DestroyGPUDevice(handle);
  }

  Gpu::Gpu()
      : device(SDL_CreateGPUDevice(
            SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_SPIRV, GPU_DEBUG,
            nullptr)) {
    if (!device) {
      throw RenderError("SDL_CreateGPUDevice");
    }
  }

  SDL_GPUDevice* Gpu::Device() const {
    return device.get();
  }

  void GpuWindow::Destroy::operator()(SDL_Window* handle) const {
    SDL_DestroyWindow(handle);
  }

  void GpuWindow::Release::operator()(SDL_Window* handle) const {
    SDL_ReleaseWindowFromGPUDevice(device, handle);
  }

  GpuWindow::GpuWindow(const Gpu& gpu, const char* title, int width, int height,
                       bool isFullscreen)
      : window(SDL_CreateWindow(
            title, width, height,
            SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY |
                (isFullscreen ? SDL_WINDOW_FULLSCREEN : 0))) {
    if (!window) {
      throw RenderError("SDL_CreateWindow");
    }
    if (!SDL_ClaimWindowForGPUDevice(gpu.Device(), window.get())) {
      throw RenderError("SDL_ClaimWindowForGPUDevice");
    }
    claim = std::unique_ptr<SDL_Window, Release>(window.get(),
                                                 Release{gpu.Device()});
  }

  SDL_Window* GpuWindow::Handle() const {
    return window.get();
  }

  SDL_GPUTextureFormat GpuWindow::ColorFormat() const {
    return SDL_GetGPUSwapchainTextureFormat(claim.get_deleter().device,
                                            window.get());
  }

}  // namespace ace::render
