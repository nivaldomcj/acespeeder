#include "app/WindowMode.hpp"

#include "assets/DataError.hpp"
#include "assets/Files.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <system_error>

namespace ace::app {

  namespace {

    constexpr std::string_view FULLSCREEN = "fullscreen";
    constexpr std::string_view WINDOW = "window";

  }  // namespace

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

  WindowMode::WindowMode(const std::optional<std::filesystem::path>& folder) {
    if (!folder) {
      return;
    }
    file = *folder / "window.txt";
    std::error_code ignored;
    if (!std::filesystem::exists(*file, ignored)) {
      return;
    }
    try {
      isFullscreen = assets::ReadTextFile(*file).starts_with(FULLSCREEN);
    } catch (const assets::DataError&) {
      isFullscreen = false;
    }
  }

  bool WindowMode::IsFullscreen() const {
    return isFullscreen;
  }

  void WindowMode::Keep(bool newFullscreen) {
    if (newFullscreen == isFullscreen) {
      return;
    }
    isFullscreen = newFullscreen;
    if (file) {
      assets::ReplaceFile(
          *file, std::string(isFullscreen ? FULLSCREEN : WINDOW) + "\n");
    }
  }

}  // namespace ace::app
