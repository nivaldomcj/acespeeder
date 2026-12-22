#pragma once

#include "render/gpu/Gpu.hpp"

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include <memory>

namespace ace::tests {

  // The graphics processor, for one test. The test is skipped on a machine
  // without one we can use.
  class TestGpu {
  public:
    TestGpu() {
      if (!SDL_Init(SDL_INIT_VIDEO)) {
        SKIP("no video: " << SDL_GetError());
      }
      try {
        gpu = std::make_unique<render::Gpu>();
      } catch (const render::RenderError& error) {
        SDL_Quit();
        SKIP("no graphics processor: " << error.what());
      }
    }
    ~TestGpu() {
      gpu.reset();
      SDL_Quit();
    }
    TestGpu(const TestGpu&) = delete;
    TestGpu& operator=(const TestGpu&) = delete;
    TestGpu(TestGpu&&) = delete;
    TestGpu& operator=(TestGpu&&) = delete;

    [[nodiscard]] const render::Gpu& Get() const {
      return *gpu;
    }

  private:
    std::unique_ptr<render::Gpu> gpu;
  };

}  // namespace ace::tests
