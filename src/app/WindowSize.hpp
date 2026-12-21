#pragma once

namespace ace::app {

  struct WindowSize {
    int width = 0;
    int height = 0;
  };

  // How much larger than the original's a window starts: as much as the
  // player has everything else (scale), or as the room on the screen allows,
  // with some left for the window's frame. Never smaller.
  [[nodiscard]] float WindowScale(float scale, const WindowSize& window,
                                  const WindowSize& room);

}  // namespace ace::app
