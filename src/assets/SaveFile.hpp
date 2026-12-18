#pragma once

#include "game/SaveData.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace ace::assets {

  // Reads savedata.dat as the original writes it, or as we do
  // (docs/formats.md, The save file), with either line ending. It never
  // fails: from the first number that is missing or damaged on, and for
  // each one out of its range, the save keeps the new save's value. The
  // original keeps 0 there, which makes every best time unbeatable, and
  // loses the attract mode's machine; neither is copied.
  game::SaveData ReadSave(std::string_view text);

  // The file, in the original's layout, with LF line ends.
  std::string WriteSave(const game::SaveData& save);

  // The save in this file, or a new one when there is no file yet. Throws a
  // DataError when it can't be read.
  game::SaveData LoadSave(const std::filesystem::path& file);

  // Writes the save to a new file beside this one, which then takes its
  // place, so that a write cut short never leaves half a save. Throws a
  // DataError when it can't.
  void StoreSave(const std::filesystem::path& file, const game::SaveData& save);

}  // namespace ace::assets
