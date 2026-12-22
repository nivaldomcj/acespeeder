#pragma once

#include "game/player/SaveData.hpp"

#include <cstdint>
#include <optional>

namespace ace::app {

  using game::WindowSize;

  // The size picked last, one of the original's three: 16:9 of the same
  // height for a wide picture.
  WindowSize SizeOf(const game::Options& options);

  // How much larger than the original's a window starts: as much as the
  // player has everything else (scale), or as the room on the screen allows,
  // with some left for the window's frame. Never smaller.
  [[nodiscard]] float WindowScale(float scale, const WindowSize& window,
                                  const WindowSize& room);

  // No larger than the room on the screen; none is no limit.
  WindowSize FitInto(const WindowSize& window, const WindowSize& room);

  // Options::ownSize of a window that is so large now. isFilling: whether it
  // is maximized or in fullscreen; picked: the size it got for the one the
  // player picked.
  std::optional<WindowSize> OwnSizeOf(const WindowSize& now, bool isFilling,
                                      const WindowSize& picked);

  // What a window does when the player has changed the options.
  enum class WindowChange : std::uint8_t {
    NONE,
    FULLSCREEN,
    // Out of fullscreen, as it was before.
    WINDOW,
    // To the size picked, out of whatever it is.
    PICKED_SIZE,
  };
  WindowChange ChangeBetween(const game::Options& before,
                             const game::Options& now);

}  // namespace ace::app
