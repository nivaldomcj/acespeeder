#include "assets/player/SettingsFile.hpp"

#include "assets/files/Files.hpp"
#include "assets/files/TextLines.hpp"
#include "game/player/Quality.hpp"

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

    // In the order of Graphics' smoothing.
    constexpr std::array<std::string_view, game::Graphics::SMOOTHINGS>
        SMOOTHINGS{"off", "2x", "4x"};

    constexpr std::array<std::string_view, 2> TEXTURES{"original", "enlarged"};

    // In Shadows' order.
    constexpr std::array<std::string_view, game::SHADOW_KINDS> SHADOWS{
        "off", "legacy", "soft", "machines", "everything",
    };

    // In SpeedEffects' order.
    constexpr std::array<std::string_view, game::SPEED_EFFECTS> SPEEDS{
        "off",
        "soft",
        "strong",
    };

    // The nearest first.
    constexpr std::array<std::string_view, game::Options::CAMERA_VIEWS> CAMERAS{
        "near",
        "normal",
        "far",
        "very far",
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

    // A window's width and height with an x between them.
    std::optional<game::WindowSize> ReadWindowSize(std::string_view value) {
      // More than any screen has.
      constexpr int LARGEST = 32'768;
      const std::size_t middle = value.find('x');
      if (middle == std::string_view::npos) {
        return std::nullopt;
      }
      const std::optional<int> width =
          Within(value.substr(0, middle), 1, LARGEST);
      const std::optional<int> height =
          Within(value.substr(middle + 1), 1, LARGEST);
      if (!width || !height) {
        return std::nullopt;
      }
      return game::WindowSize{.width = *width, .height = *height};
    }

    // One line; without a space at its end when there is no value.
    std::string Line(std::string_view name, std::string_view value) {
      return std::format("{} ={}{}\n", name, value.empty() ? "" : " ", value);
    }

    // The window's size: the picked one, or empty with one of its own, which
    // has a line like the one picked last, for the way back to it.
    std::string SizeLines(const game::Options& options) {
      const std::string_view picked =
          SIZES.at(static_cast<std::size_t>(options.chosenScreenSize));
      const std::optional<game::WindowSize>& own = options.ownSize;
      return Line("size", own ? "" : picked) +
             Line("window",
                  own ? std::format("{}x{}", own->width, own->height) : "") +
             Line("picked", own ? picked : "");
    }

    std::string GraphicsLines(const game::Graphics& graphics) {
      return Line("graphics", std::to_string(graphics.surroundings)) +
             Line("smooth",
                  SMOOTHINGS.at(static_cast<std::size_t>(graphics.smoothing))) +
             Line("glow", OnOrOffText(graphics.glow)) +
             Line("textures", TEXTURES.at(graphics.enlargedTextures ? 1 : 0)) +
             Line("skylight", OnOrOffText(graphics.skyLight)) +
             Line("reflections", OnOrOffText(graphics.reflections)) +
             Line("shadows",
                  SHADOWS.at(static_cast<std::size_t>(graphics.shadows))) +
             Line("speed",
                  SPEEDS.at(static_cast<std::size_t>(graphics.speedEffects))) +
             Line("smoke", OnOrOffText(graphics.damageSmoke));
    }

    // Each takes one line's value; a damaged one gives the first.
    void TakeSound(std::string_view name, std::string_view value,
                   game::Options& options) {
      const game::Options first;
      if (name == "music") {
        options.music = ReadOnOrOff(value).value_or(first.music);
      } else if (name == "effects") {
        options.soundEffects = ReadOnOrOff(value).value_or(first.soundEffects);
      }
    }

    // The places in SIZES that the lines name.
    struct SizesRead {
      std::optional<int> size;
      std::optional<int> picked;
    };

    void TakeGraphics(std::string_view name, std::string_view value,
                      game::Graphics& graphics) {
      const game::Graphics first;
      if (name == "graphics") {
        graphics.surroundings =
            Within(value, 0, game::Graphics::SURROUNDINGS - 1)
                .value_or(first.surroundings);
      } else if (name == "smooth") {
        graphics.smoothing =
            PlaceIn(SMOOTHINGS, value).value_or(first.smoothing);
      } else if (name == "glow") {
        graphics.glow = ReadOnOrOff(value).value_or(first.glow);
      } else if (name == "textures") {
        const auto textures = PlaceIn(TEXTURES, value);
        graphics.enlargedTextures =
            textures ? *textures == 1 : first.enlargedTextures;
      } else if (name == "skylight") {
        graphics.skyLight = ReadOnOrOff(value).value_or(first.skyLight);
      } else if (name == "reflections") {
        graphics.reflections = ReadOnOrOff(value).value_or(first.reflections);
      } else if (name == "shadows") {
        const auto kind = PlaceIn(SHADOWS, value);
        graphics.shadows =
            kind ? static_cast<game::Shadows>(*kind) : first.shadows;
      } else if (name == "speed") {
        const auto kind = PlaceIn(SPEEDS, value);
        graphics.speedEffects =
            kind ? static_cast<game::SpeedEffects>(*kind) : first.speedEffects;
      } else if (name == "smoke") {
        graphics.damageSmoke = ReadOnOrOff(value).value_or(first.damageSmoke);
      }
    }

    // Whoever likes that gets nothing new of ours from a newer version.
    bool HasOriginalLook(const game::Graphics& graphics) {
      return !graphics.enlargedTextures && !graphics.skyLight &&
             !graphics.reflections && graphics.shadows == game::Shadows::LEGACY;
    }

    // For graphics from before there were any speed effects: a preset stays the
    // one it is, and who likes the original's look gets none of ours.
    game::SpeedEffects SpeedEffectsFor(game::Graphics graphics) {
      graphics.speedEffects = game::SpeedEffects::OFF;
      return HasOriginalLook(graphics) ||
                     QualityOf(graphics) != game::Quality::CUSTOM
                 ? game::SpeedEffects::OFF
                 : game::Graphics{}.speedEffects;
    }

    // Which of the lines that older files don't have are there.
    struct NewerLines {
      bool speed = false;
      bool smoke = false;

      void Take(std::string_view name) {
        this->speed = this->speed || name == "speed";
        this->smoke = this->smoke || name == "smoke";
      }
    };

    // Gives graphics from an older file what it has no lines for.
    void FillIn(game::Graphics& graphics, const NewerLines& has) {
      if (!has.speed) {
        graphics.speedEffects = SpeedEffectsFor(graphics);
      }
      if (!has.smoke) {
        graphics.damageSmoke = !HasOriginalLook(graphics);
      }
    }

    void TakeScreen(std::string_view name, std::string_view value,
                    game::Options& options, SizesRead& sizes) {
      const game::Options first;
      if (name == "wide") {
        options.widePicture = ReadOnOrOff(value).value_or(first.widePicture);
      } else if (name == "size") {
        sizes.size = PlaceIn(SIZES, value);
      } else if (name == "window") {
        options.ownSize = ReadWindowSize(value);
      } else if (name == "picked") {
        sizes.picked = PlaceIn(SIZES, value);
      } else if (name == "fullscreen") {
        options.fullscreen = ReadOnOrOff(value).value_or(first.fullscreen);
      } else if (name == "maximized") {
        options.startsMaximized =
            ReadOnOrOff(value).value_or(first.startsMaximized);
      } else if (name == "camera") {
        options.cameraView = PlaceIn(CAMERAS, value).value_or(first.cameraView);
      } else if (name == "map") {
        options.showsMap = ReadOnOrOff(value).value_or(first.showsMap);
      } else if (name == "skipintro") {
        options.skipsIntro = ReadOnOrOff(value).value_or(first.skipsIntro);
      }
    }

    void TakeMenu(std::string_view name, std::string_view value,
                  game::RaceSetup& race) {
      const game::RaceSetup first = Settings{}.lastRace;
      if (name == "mode") {
        race.mode = ReadMode(value).value_or(first.mode);
      } else if (name == "machine") {
        race.machine = FromOne(value, game::MACHINES).value_or(first.machine);
      } else if (name == "stage") {
        race.course.stage = ReadStage(value).value_or(first.course.stage);
      } else if (name == "course") {
        race.course.course = FromOne(value, game::COURSES_PER_STAGE)
                                 .value_or(first.course.course);
      }
    }

    // Calls take with the section, the name and the value of each setting, all
    // in small letters.
    void ForEachLine(std::string_view text, const auto& take) {
      TextLines lines(text, "settings.ini");
      std::string section;
      while (lines.Next()) {
        const std::string_view line = lines.Line();
        if (line.starts_with('[') && line.ends_with(']')) {
          section = Lower(Trim(line.substr(1, line.size() - 2)));
          continue;
        }
        const std::size_t equals = line.find('=');
        if (equals != std::string_view::npos) {
          take(section, Lower(Trim(line.substr(0, equals))),
               Lower(Trim(line.substr(equals + 1))));
        }
      }
    }

  }  // namespace

  Settings ReadSettings(std::string_view text) {
    Settings settings;
    SizesRead sizes;
    game::Options& options = settings.options;
    ForEachLine(text, [&](std::string_view section, std::string_view name,
                          std::string_view value) {
      // Older files have one line for all of the look, and none for its parts.
      if (section == "screen" && name == "look" && value == "original") {
        options.graphics.enlargedTextures = false;
        options.graphics.skyLight = false;
        options.graphics.reflections = false;
        options.graphics.shadows = game::Shadows::LEGACY;
      }
    });
    NewerLines has;
    NewerLines ownHas;
    ForEachLine(text, [&](std::string_view section, std::string_view name,
                          std::string_view value) {
      if (section == "sound") {
        TakeSound(name, value, options);
      } else if (section == "screen") {
        TakeScreen(name, value, options, sizes);
        TakeGraphics(name, value, options.graphics);
        has.Take(name);
      } else if (section == "custom") {
        if (!options.ownGraphics) {
          options.ownGraphics.emplace();
        }
        TakeGraphics(name, value, *options.ownGraphics);
        ownHas.Take(name);
      } else if (section == "controls" && name == "vibration") {
        options.vibration =
            ReadOnOrOff(value).value_or(game::Options{}.vibration);
      } else if (section == "menu") {
        TakeMenu(name, value, settings.lastRace);
      }
    });
    FillIn(options.graphics, has);
    if (options.ownGraphics) {
      FillIn(*options.ownGraphics, ownHas);
    }
    if (sizes.size) {
      options.ownSize.reset();
    }
    options.chosenScreenSize =
        sizes.size.value_or(sizes.picked.value_or(options.chosenScreenSize));
    options.screenSize = options.chosenScreenSize;
    game::CourseNumber& course = settings.lastRace.course;
    if (course.course >= game::CoursesIn(course.stage)) {
      course.course = Settings{}.lastRace.course.course;
    }
    return settings;
  }

  std::string WriteSettings(const Settings& settings) {
    const game::Options& options = settings.options;
    const game::RaceSetup& race = settings.lastRace;
    // The player's own graphics, while a preset is on.
    const std::string custom =
        options.ownGraphics
            ? std::format("[custom]\n{}\n", GraphicsLines(*options.ownGraphics))
            : "";
    return std::format(
        "{}\n"
        "[sound]\nmusic = {}\neffects = {}\n\n"
        "[screen]\n{}wide = {}\n{}fullscreen = {}\nmaximized = {}\n"
        "camera = {}\nmap = {}\nskipintro = {}\n\n"
        "{}"
        "[controls]\nvibration = {}\n\n"
        "[menu]\nmode = {}\nmachine = {}\nstage = {}\ncourse = {}\n",
        HEADING, OnOrOffText(options.music), OnOrOffText(options.soundEffects),
        GraphicsLines(options.graphics), OnOrOffText(options.widePicture),
        SizeLines(options), OnOrOffText(options.fullscreen),
        OnOrOffText(options.startsMaximized),
        CAMERAS.at(static_cast<std::size_t>(options.cameraView)),
        OnOrOffText(options.showsMap), OnOrOffText(options.skipsIntro), custom,
        OnOrOffText(options.vibration),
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
