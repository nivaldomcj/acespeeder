#pragma once

#include "game/race/Replay.hpp"

#include <string>
#include <string_view>

namespace ace::assets {

  // Reads a replay the original wrote, or we did (docs/formats.md, Replays).
  // Throws a DataError with the file's name when it is damaged.
  game::Replay ReadReplay(std::string_view text, std::string_view fileName);

  // The file, as the original writes it. A run too long for the original,
  // which would overflow, is split into several, which it reads well. A
  // steering and a strength that aren't the original's and a use of the brake
  // get a line each after the runs, where the original no longer reads.
  std::string WriteReplay(const game::Replay& replay);

}  // namespace ace::assets
