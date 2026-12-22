#pragma once

#include "platform/input/Touches.hpp"
#include "render/gpu/Gpu.hpp"
#include "render/gpu/Renderer.hpp"
#include "render/gpu/Scene.hpp"

#include <map>

namespace ace::app {

  // Shows the buttons that fingers work. Their pictures are our own, drawn
  // as large as they are needed.
  class TouchButtons {
  public:
    // The Gpu must outlive it.
    explicit TouchButtons(const render::Gpu& gpu);

    // Puts the buttons on top of a scene. scale: how many of the window's
    // pixels make a point.
    void AddTo(render::Scene& scene, const platform::Touches& touches,
               float scale);

  private:
    struct Key {
      platform::Touches::Button button = platform::Touches::Button::PUSH;
      bool isHeld = false;
      int size = 0;

      auto operator<=>(const Key&) const = default;
    };

    const render::Gpu* gpu;
    std::map<Key, render::Texture> textures;
  };

}  // namespace ace::app
