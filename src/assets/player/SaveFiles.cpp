#include "assets/player/SaveFiles.hpp"

#include "assets/files/Files.hpp"

namespace ace::assets {

  namespace {

    constexpr const char* ORIGINAL = "savedata.dat";
    constexpr const char* REMIX = "savedata_remix.dat";

  }  // namespace

  SaveFiles::SaveFiles(const std::optional<std::filesystem::path>& folder,
                       bool hasRemix)
      : folder(folder), hasRemix(hasRemix) {
    if (folder) {
      original = *folder / ORIGINAL;
    }
    if (folder && hasRemix) {
      remix = *folder / REMIX;
    }
  }

  game::SaveData SaveFiles::Load(const Report& report) {
    game::SaveData save;
    if (original) {
      try {
        save = LoadSave(*original);
      } catch (const DataError& error) {
        report(error);
        original.reset();
      }
    }
    if (remix) {
      try {
        LoadRemixSave(*remix, save);
      } catch (const DataError& error) {
        report(error);
        remix.reset();
      }
    }
    return save;
  }

  void SaveFiles::Store(const game::SaveData& save, SaveLayout layout,
                        const Report& report) const {
    if (original) {
      try {
        StoreSave(*original, save, layout);
      } catch (const DataError& error) {
        report(error);
      }
    }
    if (remix) {
      try {
        StoreRemixSave(*remix, save);
      } catch (const DataError& error) {
        report(error);
      }
    }
  }

  void SaveFiles::StartOver(const game::SaveData& fresh, SaveLayout layout,
                            const Report& report) {
    if (!folder) {
      return;
    }
    original = *folder / ORIGINAL;
    if (hasRemix) {
      remix = *folder / REMIX;
    } else {
      try {
        Remove(*folder / REMIX);
      } catch (const DataError& error) {
        report(error);
      }
    }
    Store(fresh, layout, report);
  }

}  // namespace ace::assets
