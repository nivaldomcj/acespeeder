#pragma once

#include "game/player/SaveData.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace ace::assets {

  // Reads savedata.dat as the original writes it, or as we do
  // (docs/formats.md, The save file), with either line ending. It never
  // fails: from the first number that is missing or damaged on, and for
  // each one out of its range, the save keeps the new save's value. The
  // original keeps 0 there, which makes every best time unbeatable, and
  // loses the attract mode's machine; neither is copied. The options are
  // read where the file still has them, for a player who has no
  // settings.ini yet.
  game::SaveData ReadSave(std::string_view text);

  // What a written save holds: the progress only, the original's first 80
  // lines (the times, the ranks and the attract mode's turn), as settings.ini
  // keeps the options; or the whole of the original's layout, with them,
  // while there is no settings.ini to keep them.
  enum class SaveLayout : std::uint8_t { PROGRESS, WHOLE };

  // The file, with LF line ends.
  std::string WriteSave(const game::SaveData& save,
                        SaveLayout layout = SaveLayout::PROGRESS);

  // The remix keeps its progress in a file of its own beside that one,
  // savedata_remix.dat, in the same layout, and so do we: these take and give
  // the remix's part of the save. The attract mode's machine is the other
  // file's.
  void ReadRemixSave(std::string_view text, game::SaveData& save);
  std::string WriteRemixSave(const game::SaveData& save);

  // The save in this file, or a new one when there is no file yet. Throws a
  // DataError when it can't be read.
  game::SaveData LoadSave(const std::filesystem::path& file);

  // Writes the save over the one in this file, if any. Throws a DataError
  // when it can't.
  void StoreSave(const std::filesystem::path& file, const game::SaveData& save,
                 SaveLayout layout = SaveLayout::PROGRESS);

  // The same for the remix's file. Without one the save keeps what it has.
  void LoadRemixSave(const std::filesystem::path& file, game::SaveData& save);
  void StoreRemixSave(const std::filesystem::path& file,
                      const game::SaveData& save);

}  // namespace ace::assets
