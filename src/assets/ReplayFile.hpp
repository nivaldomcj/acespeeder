#pragma once

#include "game/Replay.hpp"

#include <string_view>

namespace ace::assets {

  // Reads a replay the original wrote (docs/formats.md, Replays). Throws a
  // DataError with the file's name when it is damaged.
  game::Replay ReadReplay(std::string_view text, std::string_view fileName);

}  // namespace ace::assets
