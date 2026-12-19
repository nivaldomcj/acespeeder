#pragma once

#include <filesystem>
#include <optional>

namespace ace::platform {

  // The folder the system gives the game for its own files (on a Mac, in
  // Application Support): the player's save and replays are kept there.
  // None, with the reason in SDL_GetError, when there is no such folder.
  std::optional<std::filesystem::path> SavePlace();

}  // namespace ace::platform
