#pragma once

#include "render/Font.hpp"

#include <filesystem>

namespace ace::app {

  // The font of the game's words, Arial Black: the one the player's build
  // put in the data folder or, without it, the system's own copy. Throws
  // DataError, with what to do, when there is neither.
  render::Font LoadGameFont(const std::filesystem::path& data);

}  // namespace ace::app
