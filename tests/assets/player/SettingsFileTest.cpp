#include "PlayerFiles.hpp"
#include "assets/files/DataError.hpp"
#include "assets/player/SettingsFile.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <filesystem>
#include <format>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>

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
using ace::game::Shadows;

namespace {

  // None of them is the first.
  Settings Changed() {
    return {
        .options =
            {
                .graphics = 5,
                .music = false,
                .soundEffects = false,
                .screenSize = 2,
                .chosenScreenSize = 2,
                .vibration = false,
                .widePicture = false,
                .fullscreen = true,
                .startsMaximized = true,
                .smoothing = 2,
                .glow = false,
                .showsMap = false,
                .newLook = false,
                .shadows = Shadows::SOFT,
            },
        .lastRace =
            {
                .mode = RaceMode::PRACTICE,
                .course = {.stage = 1, .course = 4},
                .machine = 3,
            },
    };
  }

}  // namespace

TEST_CASE("the settings are written in sections, a line each") {
  CHECK(
      WriteSettings(Changed()).ends_with("[sound]\n"
                                         "music = off\n"
                                         "effects = off\n"
                                         "\n"
                                         "[screen]\n"
                                         "graphics = 5\n"
                                         "glow = off\n"
                                         "wide = off\n"
                                         "smooth = 4x\n"
                                         "size = 800x600\n"
                                         "window =\n"
                                         "picked =\n"
                                         "fullscreen = on\n"
                                         "maximized = on\n"
                                         "map = off\n"
                                         "look = original\n"
                                         "shadows = soft\n"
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
  CHECK(first.find("graphics = 0\nglow = on\nwide = on\nsmooth = 2x\nsize = "
                   "640x480\nwindow =\npicked =\n"
                   "fullscreen = off\nmaximized = off\nmap = on\n") !=
        std::string::npos);
  CHECK(first.find("[controls]\nvibration = on\n") != std::string::npos);
  CHECK(first.ends_with("mode = racing\nmachine = 1\nstage = 1\ncourse = 1\n"));
}

TEST_CASE("the settings read back as they were written") {
  const Settings settings = GENERATE(Changed(), Settings{});
  CHECK(ReadSettings(WriteSettings(settings)) == settings);
}

TEST_CASE("the smoothing is kept, off too") {
  Settings settings;
  settings.options.smoothing = GENERATE(0, 1, 2);
  CHECK(ReadSettings(WriteSettings(settings)) == settings);
  CHECK(ReadSettings("[screen]\nsmooth = off\n").options.smoothing == 0);
}

TEST_CASE("each kind of shadows has its name in the file") {
  const auto [kind, name] = GENERATE(table<Shadows, std::string_view>({
      {Shadows::OFF, "off"},
      {Shadows::LEGACY, "legacy"},
      {Shadows::SOFT, "soft"},
      {Shadows::MACHINES, "machines"},
      {Shadows::EVERYTHING, "everything"},
  }));
  Settings settings;
  settings.options.shadows = kind;
  const std::string text = WriteSettings(settings);
  CHECK(text.find(std::format("shadows = {}\n", name)) != std::string::npos);
  CHECK(ReadSettings(text) == settings);
}

TEST_CASE("who had the original's look keeps its shadows") {
  // From before there was a line for them.
  const auto read = [](std::string_view lines) {
    return ReadSettings(std::format("[screen]\n{}", lines)).options.shadows;
  };
  CHECK(read("look = original\n") == Shadows::LEGACY);
  CHECK(read("look = new\n") == Options{}.shadows);
  CHECK(read("") == Options{}.shadows);
  // A line of their own counts, wherever it stands.
  CHECK(read("look = original\nshadows = off\n") == Shadows::OFF);
  CHECK(read("shadows = off\nlook = original\n") == Shadows::OFF);
}

TEST_CASE("the size chosen is the size at the next start") {
  Settings settings;
  settings.options.chosenScreenSize = 0;
  const Options read = ReadSettings(WriteSettings(settings)).options;
  CHECK(read.screenSize == 0);
  CHECK(read.chosenScreenSize == 0);
}

TEST_CASE("a window of its own size leaves the size empty") {
  Settings settings;
  settings.options.screenSize = 2;
  settings.options.chosenScreenSize = 2;
  settings.options.ownSize = {.width = 1234, .height = 700};
  const std::string text = WriteSettings(settings);
  CHECK(text.find("size =\nwindow = 1234x700\npicked = 800x600\n") !=
        std::string::npos);
  CHECK(ReadSettings(text) == settings);
  // A size written in by hand counts, whatever stands beside it.
  for (const std::string_view lines : {
           "size = 800x600\nwindow = 1234x700\npicked = 320x240\n",
           "picked = 320x240\nwindow = 1234x700\nsize = 800x600\n",
       }) {
    const Options read =
        ReadSettings(std::format("[screen]\n{}", lines)).options;
    CHECK(read.chosenScreenSize == 2);
    CHECK(!read.ownSize);
  }
}

TEST_CASE("a window's size that can't be one is none") {
  for (const std::string_view wrong : {
           "1234",
           "x700",
           "1234x",
           "0x700",
           "1234x-5",
           "99999x700",
           "1x2x3",
           "wide",
       }) {
    CAPTURE(wrong);
    CHECK(ReadSettings(std::format("[screen]\nwindow = {}\n", wrong)) ==
          Settings{});
  }
}

TEST_CASE("older settings, without the wide picture's, have the first ones") {
  const Options read = ReadSettings(
                           "[screen]\ngraphics = 2\nsize = 320x240\n"
                           "fullscreen = on\n")
                           .options;
  CHECK(read.widePicture);
  CHECK(read.fullscreen);
  CHECK(!read.startsMaximized);
  CHECK(read.smoothing == 1);
  CHECK(read.glow);
  CHECK(read.showsMap);
  CHECK(read.newLook);
  CHECK(read.chosenScreenSize == 0);
}

TEST_CASE("a line that is no setting any more changes nothing") {
  // The counter of pictures was one once.
  Settings settings;
  settings.options.showsMap = false;
  settings.options.vibration = false;
  std::string text = WriteSettings(settings);
  const std::string map = "map = off\n";
  const std::size_t place = text.find(map);
  REQUIRE(place != std::string::npos);
  text.insert(place + map.size(), "fps = on\n");
  CHECK(ReadSettings(text) == settings);
}

TEST_CASE("a setting that can't be read keeps its first value") {
  CHECK(ReadSettings("") == Settings{});
  // Out of range, misspelt, or in another section.
  CHECK(ReadSettings(
            "[sound]\nmusic = maybe\n"
            "[screen]\ngraphics = 8\nsize = 1024x768\n"
            "glow = 1\nfullscreen = 1\nwide = 16:9\nsmooth = 8x\nmaximized = "
            "yes\npicked = 1\nmap = small\nlook = on\nshadows = 3\n"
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
  const SaveData started = WithSettings(save, Changed());
  CHECK(started.options == Changed().options);
  CHECK(started.bestRanks == save.bestRanks);
}

TEST_CASE("the settings are kept in their file, and none at first") {
  const ace::tests::TemporaryFolder folder("settings");
  const std::filesystem::path file = folder.Path() / "settings.ini";
  CHECK(LoadSettings(file) == std::nullopt);
  StoreSettings(file, Changed());
  CHECK(LoadSettings(file) == Changed());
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
