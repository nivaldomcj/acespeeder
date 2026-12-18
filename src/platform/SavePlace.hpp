#pragma once

#include <filesystem>
#include <optional>

namespace ace::platform {

  // Where the player's save is kept: savedata.dat, in the folder the system
  // gives the game for its own files (on a Mac, in Application Support).
  // None, with the reason in SDL_GetError, when there is no such folder.
  std::optional<std::filesystem::path> SavePlace();

}  // namespace ace::platform
