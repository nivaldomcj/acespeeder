#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace ace::assets {

  // The texts the game draws, by what they are for. The words themselves
  // come from the player's copy of the game. SELECTED is the form a choice
  // has while the cursor is on it; ZERO is a time whose hundredths are
  // below 10.
  enum class Text : std::uint8_t {
    GAME_NAME,
    CREDITS_TITLE_START,
    CREDITS_DIRECTOR_NAME,
    CREDITS_TITLE_END,
    CREDITS_DIRECTOR,
    CREDITS_GRAPHICS,
    CREDITS_GRAPHICS_NAME,
    CREDITS_SOUND,
    CREDITS_SOUND_NAME,
    CREDITS_MUSIC,
    CREDITS_MUSIC_NAME,
    CREDITS_YOUR_RANK,
    CREDITS_PRODUCTION,
    RANK_A,
    RANK_B,
    RANK_C,
    RANK_D,
    RANK_E,
    RANK_F,
    RANK_NONE,
    MENU_NO_REPLAY,
    MENU_PASSWORD_NEEDED,
    MENU_STAGE_NEEDED,
    MENU_STAGE_NUMBER,
    MENU_STAGE_HELP,
    MENU_START,
    MENU_MODE_EXIT,
    MENU_MODE_SETTING,
    MENU_MODE_REPLAY,
    MENU_MODE_PRACTICE,
    MENU_MODE_RACING,
    MENU_MODE_HELP,
    MENU_MACHINE_HELP,
    MACHINE_1,
    MACHINE_2,
    MACHINE_3,
    MACHINE_4,
    MACHINE_5,
    MACHINE_6,
    MACHINE_7,
    MACHINE_8,
    MACHINE_SPEED,
    MACHINE_STEER,
    MACHINE_JUMP,
    OPTION_RESTART,
    OPTION_SCREEN_320,
    OPTION_SCREEN_640,
    OPTION_SCREEN_800,
    OPTION_SCREEN,
    OPTION_GRAPHICS_LIGHT,
    OPTION_GRAPHICS_OBJECTS,
    OPTION_GRAPHICS_SKY,
    OPTION_GRAPHICS_OBJECTS_LIGHT,
    OPTION_GRAPHICS_SKY_LIGHT,
    OPTION_GRAPHICS_SKY_OBJECTS,
    OPTION_GRAPHICS_ALL,
    OPTION_GRAPHICS,
    OPTION_OFF,
    OPTION_SOUND_EFFECTS,
    OPTION_SOUND_MUSIC,
    OPTION_SOUND_ALL,
    OPTION_SOUND,
    OPTION_CURSOR,
    OPTION_TITLE,
    PASSWORD_TITLE,
    PASSWORD_LETTER_B,
    PASSWORD_LETTER_C,
    PASSWORD_LETTER_D,
    PASSWORD_LETTER_E,
    PASSWORD_LETTER_F,
    PASSWORD_ALREADY_GIVEN,
    PASSWORD_RIGHT,
    PASSWORD_WRONG,
    PASSWORD_CURSOR,
    PASSWORD_HELP,
    RACE_TRY_AGAIN,
    RACE_NEXT_STAGE,
    RACE_LAP_TIME,
    RACE_LAP_TIME_ZERO,
    RACE_REPLAY,
    RACE_BEST_LAP,
    RACE_BEST_LAP_ZERO,
    RACE_BEST_TIME,
    RACE_BEST_TIME_ZERO,
    RACE_STAGE,
    PAUSE_RETURN_SELECTED,
    PAUSE_RETURN,
    PAUSE_CONTINUE_GAME,
    PAUSE_CONTINUE_GAME_SELECTED,
    PAUSE_CONTINUE_REPLAY,
    PAUSE_CONTINUE_REPLAY_SELECTED,
    PAUSE_TITLE,
    RESULT_POSITION_VALUE,
    RESULT_POSITION,
    RESULT_BEST_LAP,
    RESULT_TIME,
    RESULT_TIME_ZERO,
    RESULT_NEW_TIME,
    RESULT_NEW_TIME_ZERO,
    RESULT_TOTAL_TIME,
    RESULT_TITLE,
    SAVE_NO_SELECTED,
    SAVE_NO,
    SAVE_YES,
    SAVE_YES_SELECTED,
    SAVE_QUESTION,
    TRIAL_END_LINE_1,
    TRIAL_END_LINE_2,
    START_LOADING,
    START_WAIT,
  };

  constexpr std::size_t TEXT_COUNT = 110;

  // Every text of the game.
  class GameText {
  public:
    // Takes the texts in the order of Text. Throws DataError when one does
    // not hold the numbers its use needs.
    explicit GameText(std::array<std::string, TEXT_COUNT> texts);

    // Reads what Write wrote. Throws DataError with the file's name and the
    // line when something is wrong.
    static GameText Read(std::string_view file, std::string_view fileName);

    // A text file with one "KEY=text" line for each.
    [[nodiscard]] std::string Write() const;

    [[nodiscard]] const std::string& Get(Text key) const;

    // The text with the numbers put in place of its %d and %2d marks (%2d
    // is at least two characters wide). There must be one for each mark.
    [[nodiscard]] std::string Get(Text key, std::span<const int> numbers) const;

  private:
    std::array<std::string, TEXT_COUNT> texts;
  };

}  // namespace ace::assets
