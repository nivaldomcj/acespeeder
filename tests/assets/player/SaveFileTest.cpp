#include "PlayerFiles.hpp"
#include "assets/files/DataError.hpp"
#include "assets/files/Files.hpp"
#include "assets/player/SaveFile.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <iterator>
#include <string>
#include <string_view>

using ace::assets::LoadRemixSave;
using ace::assets::LoadSave;
using ace::assets::ReadRemixSave;
using ace::assets::ReadSave;
using ace::assets::SaveLayout;
using ace::assets::StoreRemixSave;
using ace::assets::StoreSave;
using ace::assets::WriteRemixSave;
using ace::assets::WriteSave;
using ace::game::CourseNumber;
using ace::game::NO_TIME;
using ace::game::Rank;
using ace::game::SaveData;

namespace {

  // A save with something in every field, none of them the default.
  SaveData Played() {
    SaveData save;
    save.Keep({.course = 0}, 71.049, 17.556);
    save.Keep({.stage = 5, .course = 5}, 120.5, 39.000001);
    save.Keep(0, Rank::C);
    save.Keep(1, Rank::A);
    save.attractCourse = 29;
    save.attractMachine = 6;
    save.options = {
        .graphics = {.surroundings = 5},
        .music = false,
        .soundEffects = true,
        .unused = 0,
        .screenSize = 2,
        .chosenScreenSize = 0,
    };
    return save;
  }

  // A file of ours, in the original's layout, with Windows' line ends, as
  // its text mode writes them.
  std::string WrittenByTheOriginal(int lines = 86) {
    std::string text;
    int line = 0;
    const auto add = [&](const std::string& value) {
      if (line++ < lines) {
        text += value + "\r\n";
      }
    };
    for (int course = 0; course < 36; ++course) {
      add(course == 1 ? "68.937000" : "999.990000");
      add(course == 1 ? "22.011000" : "999.990000");
    }
    for (int stage = 0; stage < 6; ++stage) {
      add(stage == 0 ? "4" : "6");
    }
    // Attract machine and course, then the options.
    for (const char* value : {"3", "17", "1", "1", "0", "1", "1", "2"}) {
      add(value);
    }
    return text;
  }

}  // namespace

TEST_CASE("a save is written in the original's first 80 lines") {
  const std::string text = WriteSave(Played());
  std::size_t lines = 0;
  for (const char c : text) {
    lines += c == '\n' ? 1 : 0;
  }
  CHECK(lines == 80);
  CHECK(text.find('\r') == std::string::npos);
  CHECK(text.starts_with("71.049000\n17.556000\n999.990000\n"));
  // The ranks, the attract mode's machine and course; the options are
  // settings.ini's.
  CHECK(text.ends_with("\n2\n0\n6\n6\n6\n6\n6\n29\n"));
  CHECK(WriteSave({}).starts_with("999.990000\n"));
}

TEST_CASE("until there are settings, a save is written whole") {
  const std::string text = WriteSave(Played(), SaveLayout::WHOLE);
  std::size_t lines = 0;
  for (const char c : text) {
    lines += c == '\n' ? 1 : 0;
  }
  CHECK(lines == 86);
  // The options too: graphics, music, effects, the unused one, the sizes.
  CHECK(text.ends_with("\n29\n5\n0\n1\n0\n2\n0\n"));
  CHECK(ReadSave(text) == Played());
}

TEST_CASE("a save reads back as it was written, without its options") {
  SaveData save = Played();
  const SaveData read = ReadSave(WriteSave(save));
  CHECK(read.options == ace::game::Options{});
  save.options = {};
  CHECK(read == save);
  CHECK(ReadSave(WriteSave({})) == SaveData{});
}

TEST_CASE("the original's own save is read") {
  const SaveData save = ReadSave(WrittenByTheOriginal());
  const CourseNumber second{.course = 1};
  CHECK(save.RecordOf(second).raceTime == 68.937);
  CHECK(save.RecordOf(second).lap == 22.011);
  CHECK(save.RecordOf({}).raceTime == NO_TIME);
  CHECK(save.bestRanks.at(0) == Rank::E);
  CHECK(save.bestRanks.at(1) == Rank::NONE);
  CHECK(save.IsOpen(1));
  CHECK(!save.IsOpen(2));
  // The original loses the machine here.
  CHECK(save.attractMachine == 3);
  CHECK(save.attractCourse == 17);
  CHECK(save.options.graphics.surroundings == 1);
  CHECK(save.options.music);
  CHECK(!save.options.soundEffects);
  CHECK(save.options.screenSize == 1);
  CHECK(save.options.chosenScreenSize == 2);
}

TEST_CASE("what a short or damaged save lacks keeps the new save's value") {
  SECTION("empty") {
    CHECK(ReadSave("") == SaveData{});
  }
  SECTION("short") {
    // Up to the second stage's rank: the rest is new.
    const SaveData save = ReadSave(WrittenByTheOriginal(73));
    CHECK(save.RecordOf({.course = 1}).raceTime == 68.937);
    CHECK(save.bestRanks.at(0) == Rank::E);
    CHECK(save.bestRanks.at(1) == Rank::NONE);
    CHECK(save.options == ace::game::Options{});
    CHECK(save.attractMachine == 0);
  }
  SECTION("damaged") {
    std::string text = WrittenByTheOriginal();
    // The first lap time of the second course.
    const std::size_t lap = text.find("22.011000");
    text.replace(lap, 9, "22.0x1000");
    const SaveData save = ReadSave(text);
    CHECK(save.RecordOf({.course = 1}).raceTime == 68.937);
    CHECK(save.RecordOf({.course = 1}).lap == NO_TIME);
    // Nothing after it is read.
    CHECK(save.bestRanks.at(0) == Rank::NONE);
    CHECK(save.attractCourse == 0);
  }
}

TEST_CASE("numbers out of their range keep the new save's value") {
  std::string text;
  for (int i = 0; i < 72; ++i) {
    // The original's slip leaves 0 where a short file ended.
    text += i == 0 ? "0.000000\n" : "-3.5\n";
  }
  text += "9\n-1\n6\n0\n5\n2\n";
  // A plus is taken, as fscanf takes it.
  text += "8\n36\n8\n+0\n0\n1\n3\n-1\n";
  const SaveData save = ReadSave(text);
  CHECK(save.RecordOf({}).raceTime == NO_TIME);
  CHECK(save.RecordOf({}).lap == NO_TIME);
  CHECK(save.bestRanks.at(0) == Rank::NONE);
  CHECK(save.bestRanks.at(1) == Rank::NONE);
  CHECK(save.bestRanks.at(3) == Rank::A);
  CHECK(save.bestRanks.at(4) == Rank::F);
  CHECK(save.bestRanks.at(5) == Rank::C);
  CHECK(save.attractMachine == 0);
  CHECK(save.attractCourse == 0);
  CHECK(save.options.graphics.surroundings == 0);
  CHECK(!save.options.music);
  CHECK(!save.options.soundEffects);
  CHECK(save.options.screenSize == 1);
  CHECK(save.options.chosenScreenSize == 1);
  CHECK(std::format("{}", save.options.unused) == "1");
}

TEST_CASE("a save is kept in its file, and a new one starts without it") {
  const ace::tests::TemporaryFolder folder("save");
  const std::filesystem::path file = folder.Path() / "savedata.dat";
  CHECK(LoadSave(file) == SaveData{});
  StoreSave(file, Played());
  // Without its options, which settings.ini keeps.
  SaveData progress = Played();
  progress.options = {};
  CHECK(LoadSave(file) == progress);
  // Written over, and nothing left beside it.
  StoreSave(file, {});
  CHECK(LoadSave(file) == SaveData{});
  CHECK(std::distance(std::filesystem::directory_iterator(folder.Path()),
                      std::filesystem::directory_iterator{}) == 1);
  // Where it can't be written.
  CHECK_THROWS_AS(StoreSave(folder.Path() / "missing" / "savedata.dat", {}),
                  ace::assets::DataError);
}

namespace {

  // The remix's own file, in its layout: 36 pairs and 6 ranks, of which it
  // uses the first four pairs of each six and three ranks.
  std::string WrittenByTheRemix() {
    constexpr std::string_view NONE = "999.990000\r\n999.990000\r\n";
    std::string text;
    for (int course = 0; course < 36; ++course) {
      if (course == 1) {
        // Its 1-2.
        text += "117.282000\r\n38.500000\r\n";
      } else if (course == 15) {
        // Its 3-4.
        text += "142.989000\r\n34.100000\r\n";
      } else {
        text += NONE;
      }
    }
    // The ranks, the attract mode's machine and course, and the options.
    for (const int value : {0, 1, 6, 6, 6, 6, 3, 11, 0, 1, 1, 1, 1, 1}) {
      text += std::format("{}\r\n", value);
    }
    return text;
  }

}  // namespace

TEST_CASE("the remix's own save is read into the stages after the original's") {
  SaveData save = Played();
  ReadRemixSave(WrittenByTheRemix(), save);
  CHECK(save.RecordOf({.stage = 6, .course = 1}).raceTime == 117.282);
  CHECK(save.RecordOf({.stage = 6, .course = 1}).lap == 38.5);
  CHECK(save.RecordOf({.stage = 8, .course = 3}).raceTime == 142.989);
  CHECK(save.RecordOf({.stage = 6}).raceTime == NO_TIME);
  CHECK(save.bestRanks.at(6) == Rank::A);
  CHECK(save.bestRanks.at(7) == Rank::B);
  CHECK(save.bestRanks.at(8) == Rank::NONE);
  CHECK(save.attractRemixCourse == 11);
  // The original's part stays, and the options.
  SaveData before = Played();
  CHECK(save.RecordOf({}) == before.RecordOf({}));
  CHECK(save.bestRanks.at(0) == before.bestRanks.at(0));
  CHECK(save.attractCourse == before.attractCourse);
  CHECK(save.attractMachine == before.attractMachine);
  CHECK(save.options == before.options);
}

TEST_CASE("the two games' saves are written apart and read back") {
  SaveData save = Played();
  save.options = {};
  save.Keep({.stage = 6}, 100.5, 20.25);
  save.Keep({.stage = 8, .course = 3}, 130.0, 30.0);
  save.Keep(7, Rank::B);
  save.attractRemixCourse = 9;
  const std::string remix = WriteRemixSave(save);
  CHECK(std::ranges::count(remix, '\n') == 80);
  CHECK(remix.starts_with("100.500000\n20.250000\n999.990000\n"));
  // The ranks of its three stages, then the attract mode's.
  CHECK(remix.ends_with("\n6\n1\n6\n6\n6\n6\n6\n9\n"));
  SaveData read = ReadSave(WriteSave(save));
  CHECK(read.RecordOf({.stage = 6}).raceTime == NO_TIME);
  CHECK(read.bestRanks.at(7) == Rank::NONE);
  ReadRemixSave(remix, read);
  CHECK(read == save);
}

TEST_CASE("a damaged save of the remix keeps the new save's values") {
  SaveData save;
  ReadRemixSave("100.5\n-1\nx\n70.0\n", save);
  CHECK(save.RecordOf({.stage = 6}).raceTime == 100.5);
  CHECK(save.RecordOf({.stage = 6}).lap == NO_TIME);
  CHECK(save.RecordOf({.stage = 6, .course = 1}).lap == NO_TIME);
  // Past the remix's twelve.
  std::string text = WrittenByTheRemix();
  text.replace(text.find("\r\n11\r\n"), 6, "\r\n12\r\n");
  ReadRemixSave(text, save);
  CHECK(save.attractRemixCourse == 0);
}

TEST_CASE("the remix's save is kept in a file of its own") {
  const ace::tests::TemporaryFolder folder("remix save");
  const std::filesystem::path file = folder.Path() / "savedata_remix.dat";
  SaveData save;
  LoadRemixSave(file, save);
  CHECK(save == SaveData{});
  save.Keep({.stage = 7, .course = 2}, 125.0, 40.0);
  StoreRemixSave(file, save);
  SaveData read;
  LoadRemixSave(file, read);
  CHECK(read == save);
  CHECK_THROWS_AS(LoadRemixSave(folder.Path(), read), ace::assets::DataError);
  CHECK_THROWS_AS(StoreRemixSave(folder.Path() / "missing" / "a.dat", save),
                  ace::assets::DataError);
}
