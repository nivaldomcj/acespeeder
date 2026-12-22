#include "app/display/PictureFrame.hpp"

#include "render/gpu/Renderer.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace ace::app {

  float PictureAspect(bool isWide, std::uint32_t width, std::uint32_t height) {
    if (!isWide || height == 0) {
      return render::SCREEN_ASPECT;
    }
    return std::max(static_cast<float>(width) / static_cast<float>(height),
                    render::SCREEN_ASPECT);
  }

  PictureFrame FrameIn(bool isWide, std::uint32_t width, std::uint32_t height,
                       const platform::WindowShape& shape,
                       std::span<const platform::Touches::Shown> buttons) {
    PictureFrame frame{.aspect = PictureAspect(isWide, width, height)};
    const render::Area area = render::AreaOf(frame.aspect, width, height);
    frame.scale = render::PixelScaleOf(area, frame.aspect);
    if (area.width == 0 || area.height == 0 || shape.width <= 0.0f) {
      return frame;
    }
    // On a whole pixel, so that the middle looks as it does without the
    // sides.
    const float across = frame.scale.across;
    frame.margin = std::round((static_cast<float>(area.width) -
                               render::SCREEN_WIDTH * across) /
                              2.0f) /
                   across;
    const float pixels = static_cast<float>(width) / shape.width;
    const auto left = static_cast<float>(area.left);
    const auto top = static_cast<float>(area.top);
    // How far into the picture something reaches from the window's edge.
    const auto hidden = [&](float edge) {
      const float reach = (edge - platform::SPARE_EDGE) * pixels - left;
      return std::max(reach / across, 0.0f);
    };
    std::vector<render::Rectangle> covered;
    covered.reserve(buttons.size());
    for (const platform::Touches::Shown& button : buttons) {
      const platform::ButtonPlace& place = button.place;
      const auto x = [&](float points) {
        return (points * pixels - left) / across - frame.margin;
      };
      const auto y = [&](float points) {
        return (points * pixels - top) / frame.scale.down;
      };
      covered.push_back({
          .left = x(place.left),
          .top = y(place.top),
          .right = x(place.left + place.size),
          .bottom = y(place.top + place.size),
      });
    }
    frame.room = Room(hidden(shape.left) - frame.margin,
                      render::SCREEN_WIDTH + frame.margin - hidden(shape.right),
                      std::move(covered));
    return frame;
  }

}  // namespace ace::app
