#include "app/WindowSize.hpp"

#include <algorithm>

namespace ace::app {

  float WindowScale(float scale, const WindowSize& window,
                    const WindowSize& room) {
    // The frame is the title bar and a thin edge.
    constexpr float SHARE = 0.9f;
    const auto fitting = [](int length, int space) {
      return SHARE * static_cast<float>(space) / static_cast<float>(length);
    };
    return std::max(1.0f, std::min({
                              scale,
                              fitting(window.width, room.width),
                              fitting(window.height, room.height),
                          }));
  }

}  // namespace ace::app
