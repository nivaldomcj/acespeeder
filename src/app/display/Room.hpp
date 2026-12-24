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

    // The same with one more place taken, as if by a button.
    [[nodiscard]] Room Without(const render::Rectangle& taken) const;

    // The first and the last free place between these two heights.
    [[nodiscard]] float Left(float top, float bottom) const;
    [[nodiscard]] float Right(float top, float bottom) const;

    // Whether no button lies over a place.
    [[nodiscard]] bool IsFree(const render::Rectangle& place) const;

    // Where a part of the display goes that the original has here, near its
    // picture's left or right side: as near to the room's own side, beside
    // the buttons there. Where that leaves too little for it, above them.
    [[nodiscard]] render::Rectangle AtLeft(
        const render::Rectangle& place) const;
    [[nodiscard]] render::Rectangle AtRight(
        const render::Rectangle& place) const;

    // The same place, or the next one above the buttons that lie over it.
    [[nodiscard]] render::Rectangle Above(render::Rectangle place) const;

  private:
    float left = 0.0f;
    float right = render::SCREEN_WIDTH;
    std::vector<render::Rectangle> buttons;
  };

}  // namespace ace::app
