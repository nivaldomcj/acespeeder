#include "app/WindowMode.hpp"

#include "assets/DataError.hpp"
#include "assets/Files.hpp"

#include <string>
#include <string_view>
#include <system_error>

namespace ace::app {

  namespace {

    constexpr std::string_view FULLSCREEN = "fullscreen";
    constexpr std::string_view WINDOW = "window";

  }  // namespace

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
