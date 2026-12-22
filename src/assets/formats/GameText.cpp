#include "assets/formats/GameText.hpp"

#include "assets/files/DataError.hpp"
#include "assets/files/TextLines.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <utility>

namespace ace::assets {

  namespace {

    struct Entry {
      Text key = Text::GAME_NAME;
      std::string_view name;
      // How many numbers the game puts into it.
      std::size_t numbers = 0;
    };

    constexpr std::array<Entry, TEXT_COUNT> ENTRIES{
        {
            {.key = Text::GAME_NAME, .name = "GAME_NAME"},
            {.key = Text::CREDITS_TITLE_START, .name = "CREDITS_TITLE_START"},
            {
                .key = Text::CREDITS_DIRECTOR_NAME,
                .name = "CREDITS_DIRECTOR_NAME",
            },
            {.key = Text::CREDITS_TITLE_END, .name = "CREDITS_TITLE_END"},
            {.key = Text::CREDITS_DIRECTOR, .name = "CREDITS_DIRECTOR"},
            {.key = Text::CREDITS_GRAPHICS, .name = "CREDITS_GRAPHICS"},
            {
                .key = Text::CREDITS_GRAPHICS_NAME,
                .name = "CREDITS_GRAPHICS_NAME",
            },
            {.key = Text::CREDITS_SOUND, .name = "CREDITS_SOUND"},
            {.key = Text::CREDITS_SOUND_NAME, .name = "CREDITS_SOUND_NAME"},
            {.key = Text::CREDITS_MUSIC, .name = "CREDITS_MUSIC"},
            {.key = Text::CREDITS_MUSIC_NAME, .name = "CREDITS_MUSIC_NAME"},
            {.key = Text::CREDITS_YOUR_RANK, .name = "CREDITS_YOUR_RANK"},
            {.key = Text::CREDITS_PRODUCTION, .name = "CREDITS_PRODUCTION"},
            {.key = Text::RANK_A, .name = "RANK_A"},
            {.key = Text::RANK_B, .name = "RANK_B"},
            {.key = Text::RANK_C, .name = "RANK_C"},
            {.key = Text::RANK_D, .name = "RANK_D"},
            {.key = Text::RANK_E, .name = "RANK_E"},
            {.key = Text::RANK_F, .name = "RANK_F"},
            {.key = Text::RANK_NONE, .name = "RANK_NONE"},
            {.key = Text::MENU_NO_REPLAY, .name = "MENU_NO_REPLAY"},
            {.key = Text::MENU_PASSWORD_NEEDED, .name = "MENU_PASSWORD_NEEDED"},
            {
                .key = Text::MENU_STAGE_NEEDED,
                .name = "MENU_STAGE_NEEDED",
                .numbers = 1,
            },
            {
                .key = Text::MENU_STAGE_NUMBER,
                .name = "MENU_STAGE_NUMBER",
                .numbers = 1,
            },
            {.key = Text::MENU_STAGE_HELP, .name = "MENU_STAGE_HELP"},
            {.key = Text::MENU_START, .name = "MENU_START"},
            {.key = Text::MENU_MODE_EXIT, .name = "MENU_MODE_EXIT"},
            {.key = Text::MENU_MODE_SETTING, .name = "MENU_MODE_SETTING"},
            {.key = Text::MENU_MODE_REPLAY, .name = "MENU_MODE_REPLAY"},
            {.key = Text::MENU_MODE_PRACTICE, .name = "MENU_MODE_PRACTICE"},
            {.key = Text::MENU_MODE_RACING, .name = "MENU_MODE_RACING"},
            {.key = Text::MENU_MODE_HELP, .name = "MENU_MODE_HELP"},
            {.key = Text::MENU_MACHINE_HELP, .name = "MENU_MACHINE_HELP"},
            {.key = Text::MACHINE_1, .name = "MACHINE_1"},
            {.key = Text::MACHINE_2, .name = "MACHINE_2"},
            {.key = Text::MACHINE_3, .name = "MACHINE_3"},
            {.key = Text::MACHINE_4, .name = "MACHINE_4"},
            {.key = Text::MACHINE_5, .name = "MACHINE_5"},
            {.key = Text::MACHINE_6, .name = "MACHINE_6"},
            {.key = Text::MACHINE_7, .name = "MACHINE_7"},
            {.key = Text::MACHINE_8, .name = "MACHINE_8"},
            {.key = Text::MACHINE_SPEED, .name = "MACHINE_SPEED"},
            {.key = Text::MACHINE_STEER, .name = "MACHINE_STEER"},
            {.key = Text::MACHINE_JUMP, .name = "MACHINE_JUMP"},
            {.key = Text::OPTION_RESTART, .name = "OPTION_RESTART"},
            {.key = Text::OPTION_SCREEN_320, .name = "OPTION_SCREEN_320"},
            {.key = Text::OPTION_SCREEN_640, .name = "OPTION_SCREEN_640"},
            {.key = Text::OPTION_SCREEN_800, .name = "OPTION_SCREEN_800"},
            {.key = Text::OPTION_SCREEN, .name = "OPTION_SCREEN"},
            {
                .key = Text::OPTION_GRAPHICS_LIGHT,
                .name = "OPTION_GRAPHICS_LIGHT",
            },
            {
                .key = Text::OPTION_GRAPHICS_OBJECTS,
                .name = "OPTION_GRAPHICS_OBJECTS",
            },
            {.key = Text::OPTION_GRAPHICS_SKY, .name = "OPTION_GRAPHICS_SKY"},
            {
                .key = Text::OPTION_GRAPHICS_OBJECTS_LIGHT,
                .name = "OPTION_GRAPHICS_OBJECTS_LIGHT",
            },
            {
                .key = Text::OPTION_GRAPHICS_SKY_LIGHT,
                .name = "OPTION_GRAPHICS_SKY_LIGHT",
            },
            {
                .key = Text::OPTION_GRAPHICS_SKY_OBJECTS,
                .name = "OPTION_GRAPHICS_SKY_OBJECTS",
            },
            {.key = Text::OPTION_GRAPHICS_ALL, .name = "OPTION_GRAPHICS_ALL"},
            {.key = Text::OPTION_GRAPHICS, .name = "OPTION_GRAPHICS"},
            {.key = Text::OPTION_OFF, .name = "OPTION_OFF"},
            {.key = Text::OPTION_SOUND_EFFECTS, .name = "OPTION_SOUND_EFFECTS"},
            {.key = Text::OPTION_SOUND_MUSIC, .name = "OPTION_SOUND_MUSIC"},
            {.key = Text::OPTION_SOUND_ALL, .name = "OPTION_SOUND_ALL"},
            {.key = Text::OPTION_SOUND, .name = "OPTION_SOUND"},
            {.key = Text::OPTION_CURSOR, .name = "OPTION_CURSOR"},
            {.key = Text::OPTION_TITLE, .name = "OPTION_TITLE"},
            {.key = Text::PASSWORD_TITLE, .name = "PASSWORD_TITLE"},
            {.key = Text::PASSWORD_LETTER_B, .name = "PASSWORD_LETTER_B"},
            {.key = Text::PASSWORD_LETTER_C, .name = "PASSWORD_LETTER_C"},
            {.key = Text::PASSWORD_LETTER_D, .name = "PASSWORD_LETTER_D"},
            {.key = Text::PASSWORD_LETTER_E, .name = "PASSWORD_LETTER_E"},
            {.key = Text::PASSWORD_LETTER_F, .name = "PASSWORD_LETTER_F"},
            {
                .key = Text::PASSWORD_ALREADY_GIVEN,
                .name = "PASSWORD_ALREADY_GIVEN",
            },
            {.key = Text::PASSWORD_RIGHT, .name = "PASSWORD_RIGHT"},
            {.key = Text::PASSWORD_WRONG, .name = "PASSWORD_WRONG"},
            {.key = Text::PASSWORD_CURSOR, .name = "PASSWORD_CURSOR"},
            {.key = Text::PASSWORD_HELP, .name = "PASSWORD_HELP"},
            {.key = Text::RACE_TRY_AGAIN, .name = "RACE_TRY_AGAIN"},
            {.key = Text::RACE_NEXT_STAGE, .name = "RACE_NEXT_STAGE"},
            {.key = Text::RACE_LAP_TIME, .name = "RACE_LAP_TIME", .numbers = 2},
            {
                .key = Text::RACE_LAP_TIME_ZERO,
                .name = "RACE_LAP_TIME_ZERO",
                .numbers = 2,
            },
            {.key = Text::RACE_REPLAY, .name = "RACE_REPLAY"},
            {.key = Text::RACE_BEST_LAP, .name = "RACE_BEST_LAP", .numbers = 2},
            {
                .key = Text::RACE_BEST_LAP_ZERO,
                .name = "RACE_BEST_LAP_ZERO",
                .numbers = 2,
            },
            {
                .key = Text::RACE_BEST_TIME,
                .name = "RACE_BEST_TIME",
                .numbers = 2,
            },
            {
                .key = Text::RACE_BEST_TIME_ZERO,
                .name = "RACE_BEST_TIME_ZERO",
                .numbers = 2,
            },
            {.key = Text::RACE_STAGE, .name = "RACE_STAGE", .numbers = 2},
            {
                .key = Text::PAUSE_RETURN_SELECTED,
                .name = "PAUSE_RETURN_SELECTED",
            },
            {.key = Text::PAUSE_RETURN, .name = "PAUSE_RETURN"},
            {.key = Text::PAUSE_CONTINUE_GAME, .name = "PAUSE_CONTINUE_GAME"},
            {
                .key = Text::PAUSE_CONTINUE_GAME_SELECTED,
                .name = "PAUSE_CONTINUE_GAME_SELECTED",
            },
            {
                .key = Text::PAUSE_CONTINUE_REPLAY,
                .name = "PAUSE_CONTINUE_REPLAY",
            },
            {
                .key = Text::PAUSE_CONTINUE_REPLAY_SELECTED,
                .name = "PAUSE_CONTINUE_REPLAY_SELECTED",
            },
            {.key = Text::PAUSE_TITLE, .name = "PAUSE_TITLE"},
            {
                .key = Text::RESULT_POSITION_VALUE,
                .name = "RESULT_POSITION_VALUE",
                .numbers = 1,
            },
            {.key = Text::RESULT_POSITION, .name = "RESULT_POSITION"},
            {.key = Text::RESULT_BEST_LAP, .name = "RESULT_BEST_LAP"},
            {.key = Text::RESULT_TIME, .name = "RESULT_TIME", .numbers = 2},
            {
                .key = Text::RESULT_TIME_ZERO,
                .name = "RESULT_TIME_ZERO",
                .numbers = 2,
            },
            {
                .key = Text::RESULT_NEW_TIME,
                .name = "RESULT_NEW_TIME",
                .numbers = 2,
            },
            {
                .key = Text::RESULT_NEW_TIME_ZERO,
                .name = "RESULT_NEW_TIME_ZERO",
                .numbers = 2,
            },
            {.key = Text::RESULT_TOTAL_TIME, .name = "RESULT_TOTAL_TIME"},
            {.key = Text::RESULT_TITLE, .name = "RESULT_TITLE"},
            {.key = Text::SAVE_NO_SELECTED, .name = "SAVE_NO_SELECTED"},
            {.key = Text::SAVE_NO, .name = "SAVE_NO"},
            {.key = Text::SAVE_YES, .name = "SAVE_YES"},
            {.key = Text::SAVE_YES_SELECTED, .name = "SAVE_YES_SELECTED"},
            {.key = Text::SAVE_QUESTION, .name = "SAVE_QUESTION"},
            {.key = Text::TRIAL_END_LINE_1, .name = "TRIAL_END_LINE_1"},
            {.key = Text::TRIAL_END_LINE_2, .name = "TRIAL_END_LINE_2"},
            {.key = Text::START_LOADING, .name = "START_LOADING"},
            {.key = Text::START_WAIT, .name = "START_WAIT"},
        },
    };

    constexpr bool InOrder() {
      for (std::size_t i = 0; i < ENTRIES.size(); ++i) {
        if (static_cast<std::size_t>(ENTRIES.at(i).key) != i) {
          return false;
        }
      }
      return true;
    }
    static_assert(InOrder(), "ENTRIES must follow the order of Text");

    constexpr std::string_view HEADER =
        "# The texts of AceSpeeder!, read from the player's copy of the game\n"
        "# by ace_extract. %d and %2d are where the game puts numbers.\n";

    constexpr std::string_view NUMBER = "%d";
    constexpr std::string_view WIDE_NUMBER = "%2d";

    // The number marks in the text, or nothing if it has any other mark.
    std::optional<std::size_t> CountNumbers(std::string_view text) {
      std::size_t count = 0;
      for (std::size_t at = text.find('%'); at != std::string_view::npos;
           at = text.find('%', at + 1)) {
        const std::string_view mark = text.substr(at);
        if (!mark.starts_with(NUMBER) && !mark.starts_with(WIDE_NUMBER)) {
          return std::nullopt;
        }
        ++count;
      }
      return count;
    }

  }  // namespace

  GameText::GameText(std::array<std::string, TEXT_COUNT> texts)
      : texts(std::move(texts)) {
    for (const Entry& entry : ENTRIES) {
      const std::string& text = Get(entry.key);
      const bool plain = std::ranges::all_of(
          text, [](char c) { return c >= ' ' && c <= '~'; });
      if (text.empty() || !plain || CountNumbers(text) != entry.numbers) {
        throw DataError(
            std::format("the game's text {} is not as expected", entry.name));
      }
    }
  }

  GameText GameText::Read(std::string_view file, std::string_view fileName) {
    std::array<std::string, TEXT_COUNT> texts;
    TextLines lines(file, fileName);
    while (lines.Next()) {
      const std::string_view line = lines.Line();
      const std::size_t split = std::min(line.find('='), line.size());
      const std::string_view name = line.substr(0, split);
      const auto* const entry = std::ranges::find(ENTRIES, name, &Entry::name);
      if (split == line.size() || entry == ENTRIES.end()) {
        lines.Fail("expected a known key, = and a text");
      }
      std::string& text = texts.at(static_cast<std::size_t>(entry->key));
      if (!text.empty()) {
        lines.Fail("this key was already given");
      }
      text = line.substr(split + 1);
    }
    for (const Entry& entry : ENTRIES) {
      if (texts.at(static_cast<std::size_t>(entry.key)).empty()) {
        throw DataError(std::format("{} lacks {}", fileName, entry.name));
      }
    }
    return GameText(std::move(texts));
  }

  std::string GameText::Write() const {
    std::string file(HEADER);
    for (const Entry& entry : ENTRIES) {
      file += std::format("{}={}\n", entry.name, Get(entry.key));
    }
    return file;
  }

  const std::string& GameText::Get(Text key) const {
    return texts.at(static_cast<std::size_t>(key));
  }

  std::string GameText::Get(Text key, std::span<const int> numbers) const {
    const std::string& text = Get(key);
    if (CountNumbers(text) != numbers.size()) {
      throw std::invalid_argument("a text got the wrong count of numbers");
    }
    std::string result;
    std::string_view left = text;
    for (const int number : numbers) {
      const std::size_t at = left.find('%');
      const bool wide = left.substr(at).starts_with(WIDE_NUMBER);
      result += left.substr(0, at);
      result += wide ? std::format("{:2}", number) : std::to_string(number);
      left.remove_prefix(at + (wide ? WIDE_NUMBER : NUMBER).size());
    }
    result += left;
    return result;
  }

}  // namespace ace::assets
