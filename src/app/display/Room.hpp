#pragma once

#include "render/gpu/Scene.hpp"

#include <vector>

namespace ace::app {

  // How far the race's display can go to the sides, in the original's units:
  // 0 to 640 is its own picture, and a wide one has more on both sides. It
  // ends where the screen's edges or the touch buttons cover the picture.
  class Room {
  public:
    // The original's.
    Room() = default;
    // buttons: what lies over the picture.
    Room(float left, float right, std::vector<render::Rectangle> buttons = {});

    // The first and the last free place between these two heights.
    [[nodiscard]] float Left(float top, float bottom) const;
    [[nodiscard]] float Right(float top, float bottom) const;

  private:
    float left = 0.0f;
    float right = render::SCREEN_WIDTH;
    std::vector<render::Rectangle> buttons;
  };

}  // namespace ace::app
