#pragma once

#include <filesystem>
#include <optional>

namespace ace::platform {

  // Where the game's data folder belongs: next to the program, or inside the
  // app on iOS and Android, where assets::Mount makes it readable. None, with
  // the reason in SDL_GetError, when the system doesn't say where the program
  // is.
  std::optional<std::filesystem::path> DataPlace();

}  // namespace ace::platform
