#include "render/Gpu.hpp"

#include <utility>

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
      // SDL takes Direct3D 12 before Vulkan where a system has both.
      : device(SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL |
                                       SDL_GPU_SHADERFORMAT_SPIRV |
                                       SDL_GPU_SHADERFORMAT_DXIL,
                                   GPU_DEBUG, nullptr)) {
    if (!device) {
      throw RenderError("SDL_CreateGPUDevice");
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

  void GpuWindow::WaitForPicture() {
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
