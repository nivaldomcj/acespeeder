#pragma once

#include "assets/files/DataError.hpp"
#include "assets/player/SaveFile.hpp"
#include "game/player/SaveData.hpp"

#include <filesystem>
#include <functional>
#include <optional>

namespace ace::assets {

  // The player's save in its two files, savedata.dat and, for a player who
  // has the remix, savedata_remix.dat. What happens to one never costs the
  // player the other.
  class SaveFiles {
  public:
    // folder: none when the system has none for the game's own files, and
    // nothing is kept. Without the remix its file is left alone until the
    // player starts over.
    SaveFiles(const std::optional<std::filesystem::path>& folder,
              bool hasRemix);

    // Told why a file can't be read or written.
    using Report = std::function<void(const DataError&)>;

    // What earlier runs left, or a new save. A file that is there but can't
    // be read is left alone: its part starts afresh, and Store passes it by.
    game::SaveData Load(const Report& report);

    // Writes the save over the last one. layout: savedata.dat's.
    void Store(const game::SaveData& save, SaveLayout layout,
               const Report& report) const;

    // Puts a new save, which has only the options of the old one, in the
    // place of both files, also of one that couldn't be read, which Store
    // keeps again from then on. Without the remix its file is taken away, as
    // it would be back with it. A file that is reported is still the old one.
    void StartOver(const game::SaveData& fresh, SaveLayout layout,
                   const Report& report);

  private:
    std::optional<std::filesystem::path> folder;
    bool hasRemix = false;
    std::optional<std::filesystem::path> original;
    std::optional<std::filesystem::path> remix;
  };

}  // namespace ace::assets
