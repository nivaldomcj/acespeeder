#pragma once

#include "game/Game.hpp"
#include "platform/Touches.hpp"
#include "render/Gpu.hpp"
#include "render/Renderer.hpp"
#include "render/Scene.hpp"

#include <map>

namespace ace::app {

  // What fingers do on the screen the game is on.
  platform::Touches::Use TouchUseOf(const game::Game& game);

  // Whether going back means something in the game now, if only a pause: if
  // not, it leads out of the game on Android.
  bool HasWayBack(const game::Game& game);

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
