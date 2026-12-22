#include "assets/SettingsFile.hpp"

#include "assets/Files.hpp"
#include "assets/TextLines.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <format>
#include <system_error>

namespace ace::assets {

  namespace {

    // In RaceMode's order.
    constexpr std::array<std::string_view, 3> MODES{
        "racing",
        "practice",
        "replay",
    };
    // In the order of Options' screen sizes.
    constexpr std::array<std::string_view, game::Options::SCREEN_SIZES> SIZES{
        "320x240",
        "640x480",
        "800x600",
    };

    constexpr std::string_view HEADING =
        "# AceSpeeder's settings, written again whenever one changes. A line\n"
        "# that can't be read gives its setting the first value.\n";

    std::string Lower(std::string_view text) {
      std::string lower(text);
      std::ranges::transform(lower, lower.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
      });
      return lower;
    }

    // The place of a value in a list of names.
    template <std::size_t N>
    std::optional<int> PlaceIn(const std::array<std::string_view, N>& names,
                               std::string_view value) {
      const auto found = std::ranges::find(names, value);
      if (found == names.end()) {
        return std::nullopt;
      }
      return static_cast<int>(found - names.begin());
    }

    std::optional<bool> ReadOnOrOff(std::string_view value) {
      if (value == "on") {
        return true;
      }
      if (value == "off") {
        return false;
      }
      return std::nullopt;
    }

    // A number from lowest to highest; none for anything else.
    std::optional<int> Within(std::string_view value, int lowest, int highest) {
      const std::optional<int> number = ParseInt(value);
      if (!number || *number < lowest || *number > highest) {
        return std::nullopt;
      }
      return number;
    }

    // One of the menu's choices, of so many, counted from 1 in the file.
    std::optional<int> FromOne(std::string_view value, int count) {
      const std::optional<int> number = Within(value, 1, count);
      return number ? std::optional(*number - 1) : std::nullopt;
    }

    // Before the number of a stage of the remix.
    constexpr std::string_view REMIX = "remix";

    // A stage as the menu names it: 1 to 6, or remix 1 to 3.
    std::optional<int> ReadStage(std::string_view value) {
      if (!value.starts_with(REMIX)) {
        return FromOne(value, game::STAGES);
      }
      const std::optional<int> number =
          FromOne(Trim(value.substr(REMIX.size())), game::REMIX_STAGES);
      return number ? std::optional(game::STAGES + *number) : std::nullopt;
    }

    std::string StageText(int stage) {
      return std::format("{}{}{}", game::IsRemix(stage) ? REMIX : "",
                         game::IsRemix(stage) ? " " : "",
                         game::StageInItsGame(stage) + 1);
    }

    std::string_view OnOrOffText(bool value) {
      return value ? "on" : "off";
    }

    std::optional<game::RaceMode> ReadMode(std::string_view value) {
      const std::optional<int> place = PlaceIn(MODES, value);
      if (!place) {
        return std::nullopt;
      }
      return static_cast<game::RaceMode>(*place);
    }

    // Takes one line's value; a damaged one gives the first.
    void Take(std::string_view section, std::string_view name,
              std::string_view value, Settings& settings) {
      const Settings first;
      game::Options& options = settings.options;
      game::RaceSetup& race = settings.lastRace;
      if (section == "sound" && name == "music") {
        options.music = ReadOnOrOff(value).value_or(first.options.music);
      } else if (section == "sound" && name == "effects") {
        options.soundEffects =
            ReadOnOrOff(value).value_or(first.options.soundEffects);
      } else if (section == "screen" && name == "graphics") {
        options.graphics = Within(value, 0, game::Options::GRAPHICS_LEVELS - 1)
                               .value_or(first.options.graphics);
      } else if (section == "screen" && name == "size") {
        options.chosenScreenSize =
            PlaceIn(SIZES, value).value_or(first.options.chosenScreenSize);
        options.screenSize = options.chosenScreenSize;
      } else if (section == "screen" && name == "fullscreen") {
        settings.isFullscreen = ReadOnOrOff(value).value_or(first.isFullscreen);
      } else if (section == "controls" && name == "vibration") {
        options.vibration =
            ReadOnOrOff(value).value_or(first.options.vibration);
      } else if (section == "menu" && name == "mode") {
        race.mode = ReadMode(value).value_or(first.lastRace.mode);
      } else if (section == "menu" && name == "machine") {
        race.machine =
            FromOne(value, game::MACHINES).value_or(first.lastRace.machine);
      } else if (section == "menu" && name == "stage") {
        race.course.stage =
            ReadStage(value).value_or(first.lastRace.course.stage);
      } else if (section == "menu" && name == "course") {
        race.course.course = FromOne(value, game::COURSES_PER_STAGE)
                                 .value_or(first.lastRace.course.course);
      }
    }

  }  // namespace

  Settings ReadSettings(std::string_view text) {
    Settings settings;
    TextLines lines(text, "settings.ini");
    std::string section;
    while (lines.Next()) {
      const std::string_view line = lines.Line();
      if (line.starts_with('[') && line.ends_with(']')) {
        section = Lower(Trim(line.substr(1, line.size() - 2)));
        continue;
      }
      const std::size_t equals = line.find('=');
      if (equals == std::string_view::npos) {
        continue;
      }
      Take(section, Lower(Trim(line.substr(0, equals))),
           Lower(Trim(line.substr(equals + 1))), settings);
    }
    game::CourseNumber& course = settings.lastRace.course;
    if (course.course >= game::CoursesIn(course.stage)) {
      course.course = Settings{}.lastRace.course.course;
    }
    return settings;
  }

  std::string WriteSettings(const Settings& settings) {
    const game::Options& options = settings.options;
    const game::RaceSetup& race = settings.lastRace;
    return std::format(
        "{}\n"
        "[sound]\nmusic = {}\neffects = {}\n\n"
        "[screen]\ngraphics = {}\nsize = {}\nfullscreen = {}\n\n"
        "[controls]\nvibration = {}\n\n"
        "[menu]\nmode = {}\nmachine = {}\nstage = {}\ncourse = {}\n",
        HEADING, OnOrOffText(options.music), OnOrOffText(options.soundEffects),
        options.graphics,
        SIZES.at(static_cast<std::size_t>(options.chosenScreenSize)),
        OnOrOffText(settings.isFullscreen), OnOrOffText(options.vibration),
        MODES.at(static_cast<std::size_t>(race.mode)), race.machine + 1,
        StageText(race.course.stage), race.course.course + 1);
  }

  game::SaveData WithSettings(game::SaveData save,
                              const std::optional<Settings>& settings) {
    if (settings) {
      save.options = settings->options;
    }
    return save;
  }

  std::optional<Settings> LoadSettings(const std::filesystem::path& file) {
    std::error_code error;
    if (!std::filesystem::exists(file, error) && !error) {
      return std::nullopt;
    }
    return ReadSettings(ReadTextFile(file));
  }

  void StoreSettings(const std::filesystem::path& file,
                     const Settings& settings) {
    ReplaceFile(file, WriteSettings(settings));
  }

}  // namespace ace::assets
