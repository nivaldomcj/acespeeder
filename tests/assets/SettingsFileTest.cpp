#include "PlayerFiles.hpp"
#include "assets/DataError.hpp"
#include "assets/SettingsFile.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <filesystem>
#include <iterator>
#include <optional>
#include <string>

using ace::assets::LoadSettings;
using ace::assets::ReadSettings;
using ace::assets::Settings;
using ace::assets::StoreSettings;
using ace::assets::WithSettings;
using ace::assets::WriteSettings;
using ace::game::Options;
using ace::game::RaceMode;
using ace::game::RaceSetup;
using ace::game::SaveData;

namespace {

  // None of them is the first.
  constexpr Settings CHANGED{
      .options =
          {
              .graphics = 5,
              .music = false,
              .soundEffects = false,
              .screenSize = 2,
              .chosenScreenSize = 2,
              .vibration = false,
          },
      .isFullscreen = true,
      .lastRace =
          {
              .mode = RaceMode::PRACTICE,
              .course = {.stage = 1, .course = 4},
              .machine = 3,
          },
  };

}  // namespace

TEST_CASE("the settings are written in sections, a line each") {
  CHECK(
      WriteSettings(CHANGED).ends_with("[sound]\n"
                                       "music = off\n"
                                       "effects = off\n"
                                       "\n"
                                       "[screen]\n"
                                       "graphics = 5\n"
                                       "size = 800x600\n"
                                       "fullscreen = on\n"
                                       "\n"
                                       "[controls]\n"
                                       "vibration = off\n"
                                       "\n"
                                       "[menu]\n"
                                       "mode = practice\n"
                                       "machine = 4\n"
                                       "stage = 2\n"
                                       "course = 5\n"));
  const std::string first = WriteSettings({});
  CHECK(first.starts_with('#'));
  CHECK(first.find("music = on\neffects = on\n") != std::string::npos);
  CHECK(first.find("graphics = 0\nsize = 640x480\nfullscreen = off\n") !=
        std::string::npos);
  CHECK(first.find("[controls]\nvibration = on\n") != std::string::npos);
  CHECK(first.ends_with("mode = racing\nmachine = 1\nstage = 1\ncourse = 1\n"));
}

TEST_CASE("the settings read back as they were written") {
  const Settings settings = GENERATE(CHANGED, Settings{});
  CHECK(ReadSettings(WriteSettings(settings)) == settings);
}

TEST_CASE("the size chosen is the size at the next start") {
  Settings settings;
  settings.options.chosenScreenSize = 0;
  const Options read = ReadSettings(WriteSettings(settings)).options;
  CHECK(read.screenSize == 0);
  CHECK(read.chosenScreenSize == 0);
}

TEST_CASE("a setting that can't be read keeps its first value") {
  CHECK(ReadSettings("") == Settings{});
  // Out of range, misspelt, or in another section.
  CHECK(ReadSettings("[sound]\nmusic = maybe\n"
                     "[screen]\ngraphics = 8\nsize = 1024x768\n"
                     "fullscreen = 1\n"
                     "[controls]\nvibration = strong\n"
                     "[menu]\nmode = sailing\nmachine = 0\nstage = 7\n"
                     "course = x\n"
                     "[sound]\ngraphics = 3\n") == Settings{});
  // A damaged line after a good one: the first value, not the earlier one.
  CHECK(ReadSettings("[menu]\nmode = replay\nmode = sailing\n") == Settings{});
  // Before any section, or without its equals sign.
  CHECK(ReadSettings("music = off\n[sound]\nmusic off\n") == Settings{});
}

TEST_CASE("the settings are read however they are written by hand") {
  const Settings read = ReadSettings(
      "; edited\r\n# by hand\r\n[ Sound ]\r\nMusic=OFF\r\n\r\n"
      "[menu]\r\n  mode   =  Replay  \r\nwide = on\r\n[later]\r\nsize = 1\r\n");
  Settings expected;
  expected.options.music = false;
  expected.lastRace.mode = RaceMode::REPLAY;
  CHECK(read == expected);
}

TEST_CASE("a game takes the settings' options, or an older save's") {
  SaveData save;
  save.Keep(2, ace::game::Rank::B);
  save.options.graphics = 3;
  save.options.music = false;
  // No settings.ini yet: the options the save still has.
  CHECK(WithSettings(save, std::nullopt) == save);
  const SaveData started = WithSettings(save, CHANGED);
  CHECK(started.options == CHANGED.options);
  CHECK(started.bestRanks == save.bestRanks);
}

TEST_CASE("the settings are kept in their file, and none at first") {
  const ace::tests::TemporaryFolder folder("settings");
  const std::filesystem::path file = folder.Path() / "settings.ini";
  CHECK(LoadSettings(file) == std::nullopt);
  StoreSettings(file, CHANGED);
  CHECK(LoadSettings(file) == CHANGED);
  // Written over, and nothing left beside it.
  StoreSettings(file, {});
  CHECK(LoadSettings(file) == Settings{});
  CHECK(std::distance(std::filesystem::directory_iterator(folder.Path()),
                      std::filesystem::directory_iterator{}) == 1);
  CHECK_THROWS_AS(StoreSettings(folder.Path() / "missing" / "settings.ini", {}),
                  ace::assets::DataError);
}

TEST_CASE("a last pick on the remix is written as the menu names it") {
  Settings settings;
  settings.lastRace.course = {.stage = 7, .course = 3};
  const std::string text = WriteSettings(settings);
  CHECK(text.ends_with("stage = remix 2\ncourse = 4\n"));
  CHECK(ReadSettings(text) == settings);
  const auto pick = [](std::string_view lines) {
    return ReadSettings(std::format("[menu]\n{}", lines)).lastRace.course;
  };
  using ace::game::CourseNumber;
  CHECK(pick("stage = Remix3\n") == CourseNumber{.stage = 8});
  for (const std::string_view wrong : {"remix", "remix 4", "remix 0", "7"}) {
    CAPTURE(wrong);
    CHECK(pick(std::format("stage = {}\n", wrong)) == CourseNumber{});
  }
  // The remix's stages have four courses, wherever the line stands.
  CHECK(pick("course = 5\nstage = remix 1\n") == CourseNumber{.stage = 6});
  CHECK(pick("course = 5\nstage = 6\n") ==
        CourseNumber{.stage = 5, .course = 4});
}
