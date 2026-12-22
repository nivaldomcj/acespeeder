#pragma once

#include "game/course/RaceSetup.hpp"
#include "game/player/SaveData.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace ace::assets {

  // Everything the player sets, kept in settings.ini beside the save.
  struct Settings {
    // The settings page's. ownSize is here the one the window has out of
    // fullscreen and not maximized.
    game::Options options;
    // The race picked last, on which the menu opens.
    game::RaceSetup lastRace;

    bool operator==(const Settings&) const = default;
  };

  // Reads settings.ini: sections in brackets and "name = value" lines, in
  // any case, with # for a comment. A setting whose line is missing, damaged
  // or in another section keeps its first value: it never fails.
  Settings ReadSettings(std::string_view text);

  // Of the screen sizes, the one picked last, or none for a window with a
  // size of its own, which has a line for it; of the last race, its mode,
  // machine and course, counted from 1 as the menu shows them.
  std::string WriteSettings(const Settings& settings);

  // The save a game starts with: with the settings' options, or without
  // settings, with those the save holds, where the original and older
  // versions kept them.
  game::SaveData WithSettings(game::SaveData save,
                              const std::optional<Settings>& settings);

  // The settings in this file; none when there is no file yet. Throws a
  // DataError when it can't be read.
  std::optional<Settings> LoadSettings(const std::filesystem::path& file);

  // Writes the settings over those in this file, if any. Throws a DataError
  // when it can't.
  void StoreSettings(const std::filesystem::path& file,
                     const Settings& settings);

}  // namespace ace::assets
