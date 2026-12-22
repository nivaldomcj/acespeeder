#include "PlayerFiles.hpp"
#include "assets/files/DataError.hpp"
#include "assets/files/Files.hpp"
#include "assets/player/SaveFiles.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <filesystem>
#include <optional>
#include <string>

using ace::assets::DataError;
using ace::assets::ReadTextFile;
using ace::assets::SaveFiles;
using ace::assets::SaveLayout;
using ace::game::Rank;
using ace::game::SaveData;

namespace {

  // The player's folder, and what was reported.
  struct Folder {
    ace::tests::TemporaryFolder folder{"saves"};
    std::filesystem::path original = folder.Path() / "savedata.dat";
    std::filesystem::path remix = folder.Path() / "savedata_remix.dat";
    int reports = 0;

    [[nodiscard]] SaveFiles Files(bool hasRemix = true) const {
      return {folder.Path(), hasRemix};
    }

    SaveData Load(SaveFiles& files) {
      return files.Load([this](const DataError&) { ++reports; });
    }

    void Store(const SaveFiles& files, const SaveData& save) {
      files.Store(save, SaveLayout::PROGRESS,
                  [this](const DataError&) { ++reports; });
    }
  };

  // Progress in both games.
  SaveData Played() {
    SaveData save;
    save.Keep({.stage = 5}, 80.0, 25.0);
    save.Keep(5, Rank::C);
    save.Keep({.stage = 6}, 90.0, 30.0);
    save.Keep(6, Rank::A);
    return save;
  }

}  // namespace

TEST_CASE("the save of both games is kept in their two files") {
  Folder folder;
  SaveFiles files = folder.Files();
  CHECK(folder.Load(files) == SaveData{});
  folder.Store(files, Played());
  SaveFiles later = folder.Files();
  CHECK(folder.Load(later) == Played());
  CHECK(folder.reports == 0);
}

TEST_CASE("without the remix its save is neither read nor written") {
  Folder folder;
  folder.Store(folder.Files(), Played());
  const std::string before = ReadTextFile(folder.remix);
  SaveFiles files = folder.Files(false);
  SaveData save = folder.Load(files);
  CHECK(save.bestRanks.at(5) == Rank::C);
  CHECK(save.bestRanks.at(6) == Rank::NONE);
  save.Keep(4, Rank::B);
  folder.Store(files, save);
  CHECK(ReadTextFile(folder.remix) == before);
  // It is all there when the remix is back.
  SaveFiles again = folder.Files();
  save = folder.Load(again);
  CHECK(save.bestRanks.at(4) == Rank::B);
  CHECK(save.bestRanks.at(6) == Rank::A);
  // A player who never had the remix gets no file of it.
  Folder other;
  other.Store(other.Files(false), Played());
  CHECK(std::filesystem::exists(other.original));
  CHECK(!std::filesystem::exists(other.remix));
}

TEST_CASE("a save that can't be read or written costs only its own part") {
  Folder folder;
  const bool isRemixBad = GENERATE(false, true);
  CAPTURE(isRemixBad);
  // A folder of that name can be neither read nor replaced.
  const std::filesystem::path& bad =
      isRemixBad ? folder.remix : folder.original;
  folder.Store(folder.Files(), Played());
  std::filesystem::remove(bad);
  std::filesystem::create_directories(bad / "in the way");

  // It is there from the start: it is reported once, then passed by.
  SaveFiles files = folder.Files();
  SaveData save = folder.Load(files);
  CHECK(folder.reports == 1);
  CHECK(save.bestRanks.at(5) == (isRemixBad ? Rank::C : Rank::NONE));
  CHECK(save.bestRanks.at(6) == (isRemixBad ? Rank::NONE : Rank::A));
  save.Keep(4, Rank::B);
  save.Keep(7, Rank::B);
  folder.Store(files, save);
  CHECK(folder.reports == 1);
  CHECK(std::filesystem::is_directory(bad));

  // It comes while the game runs: the other is written all the same.
  folder.Store(folder.Files(), Played());
  CHECK(folder.reports == 2);
  std::filesystem::remove_all(bad);
  SaveFiles later = folder.Files();
  save = folder.Load(later);
  CHECK(save.bestRanks.at(5) == (isRemixBad ? Rank::C : Rank::NONE));
  CHECK(save.bestRanks.at(6) == (isRemixBad ? Rank::NONE : Rank::A));
}

TEST_CASE("without a folder nothing is kept, and nothing is wrong") {
  SaveFiles files(std::nullopt, true);
  int reports = 0;
  const auto report = [&reports](const DataError&) { ++reports; };
  CHECK(files.Load(report) == SaveData{});
  files.Store(Played(), SaveLayout::WHOLE, report);
  CHECK(reports == 0);
}
