#include "assets/player/SaveFiles.hpp"

namespace ace::assets {

  SaveFiles::SaveFiles(const std::optional<std::filesystem::path>& folder,
                       bool hasRemix) {
    if (folder) {
      original = *folder / "savedata.dat";
    }
    if (folder && hasRemix) {
      remix = *folder / "savedata_remix.dat";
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

}  // namespace ace::assets
