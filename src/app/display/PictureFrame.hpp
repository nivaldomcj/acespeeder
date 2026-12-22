#pragma once

#include "app/display/Room.hpp"
#include "platform/input/TouchLayout.hpp"
#include "platform/input/Touches.hpp"
#include "render/gpu/Scene.hpp"

#include <cstdint>
#include <span>

namespace ace::app {

  // How the game's picture lies in the window.
  struct PictureFrame {
    // How many times wider than high the picture is.
    float aspect = render::SCREEN_ASPECT;
    render::PixelScale scale;
    // How many units a wide picture has on each side of the original's.
    float margin = 0.0f;
    Room room;
  };

  // The shape of the picture in a window of so many pixels: a wide one's is
  // the window's own, but never narrower than the original's 4:3.
  float PictureAspect(bool isWide, std::uint32_t width, std::uint32_t height);

  // The frame in a window of so many pixels. shape: the same window in
  // points, with what its edges hide. buttons: those that are shown in it.
  PictureFrame FrameIn(bool isWide, std::uint32_t width, std::uint32_t height,
                       const platform::WindowShape& shape,
                       std::span<const platform::Touches::Shown> buttons);

}  // namespace ace::app
