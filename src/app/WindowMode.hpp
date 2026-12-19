#pragma once

#include <filesystem>
#include <optional>

namespace ace::app {

  // Whether the game was last left in fullscreen: a small file of our own
  // beside the save, whose layout, the original's, has no place for it.
  class WindowMode {
  public:
    // folder: the player's. None: nothing is kept.
    explicit WindowMode(const std::optional<std::filesystem::path>& folder);

    // A window, the first time and when the file can't be read.
    [[nodiscard]] bool IsFullscreen() const;

    // Keeps it for the next start. Throws DataError when it can't.
    void Keep(bool newFullscreen);

  private:
    std::optional<std::filesystem::path> file;
    bool isFullscreen = false;
  };

}  // namespace ace::app
