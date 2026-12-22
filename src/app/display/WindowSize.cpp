#include "app/display/WindowSize.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

namespace ace::app {

  WindowSize SizeOf(const game::Options& options) {
    constexpr std::array<WindowSize, game::Options::SCREEN_SIZES> SIZES{
        WindowSize{.width = 320, .height = 240},
        WindowSize{.width = 640, .height = 480},
        WindowSize{.width = 800, .height = 600},
    };
    // 16:9 to the nearest whole width.
    constexpr std::array<WindowSize, game::Options::SCREEN_SIZES> WIDE{
        WindowSize{.width = 427, .height = 240},
        WindowSize{.width = 853, .height = 480},
        WindowSize{.width = 1067, .height = 600},
    };
    return (options.widePicture ? WIDE : SIZES)
        .at(static_cast<std::size_t>(options.chosenScreenSize));
  }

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

  WindowSize FitInto(const WindowSize& window, const WindowSize& room) {
    const auto fit = [](int length, int space) {
      return space > 0 ? std::min(length, space) : length;
    };
    return {
        .width = fit(window.width, room.width),
        .height = fit(window.height, room.height),
    };
  }

  std::optional<WindowSize> OwnSizeOf(const WindowSize& now, bool isFilling,
                                      const WindowSize& picked) {
    return isFilling || now != picked ? std::optional(now) : std::nullopt;
  }

  WindowChange ChangeBetween(const game::Options& before,
                             const game::Options& now) {
    const bool isPicked =
        now.chosenScreenSize != before.chosenScreenSize ||
        now.widePicture != before.widePicture ||
        (before.ownSize.has_value() && !now.ownSize.has_value());
    if (now.fullscreen && !before.fullscreen) {
      return WindowChange::FULLSCREEN;
    }
    if (isPicked && !now.fullscreen && !now.ownSize) {
      return WindowChange::PICKED_SIZE;
    }
    return before.fullscreen && !now.fullscreen ? WindowChange::WINDOW
                                                : WindowChange::NONE;
  }

}  // namespace ace::app
