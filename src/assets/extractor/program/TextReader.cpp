#include "assets/extractor/program/TextReader.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace ace::assets::extractor {

  namespace {

    struct Place {
      Text key = Text::GAME_NAME;
      std::uint32_t address = 0;
    };

    // Where each text is in AceSpeeder_window.exe. Addresses are allowed in
    // the extractor's code, which reads that one program (AGENTS.md).
    constexpr std::array<Place, TEXT_COUNT> PLACES{
        {
            {.key = Text::GAME_NAME, .address = 0x44CF44},
            {.key = Text::CREDITS_TITLE_START, .address = 0x44CF6C},
            {.key = Text::CREDITS_DIRECTOR_NAME, .address = 0x44CF58},
            {.key = Text::CREDITS_TITLE_END, .address = 0x44CF50},
            {.key = Text::CREDITS_DIRECTOR, .address = 0x44CF38},
            {.key = Text::CREDITS_GRAPHICS, .address = 0x44CF2C},
            {.key = Text::CREDITS_GRAPHICS_NAME, .address = 0x44CF1C},
            {.key = Text::CREDITS_SOUND, .address = 0x44CF10},
            {.key = Text::CREDITS_SOUND_NAME, .address = 0x44CF00},
            {.key = Text::CREDITS_MUSIC, .address = 0x44CEF4},
            {.key = Text::CREDITS_MUSIC_NAME, .address = 0x44CEEC},
            {.key = Text::CREDITS_YOUR_RANK, .address = 0x44CED8},
            {.key = Text::CREDITS_PRODUCTION, .address = 0x44CE90},
            {.key = Text::RANK_A, .address = 0x44CED0},
            {.key = Text::RANK_B, .address = 0x44CEC8},
            {.key = Text::RANK_C, .address = 0x44CEC0},
            {.key = Text::RANK_D, .address = 0x44CEB8},
            {.key = Text::RANK_E, .address = 0x44CEB0},
            {.key = Text::RANK_F, .address = 0x44CEA8},
            {.key = Text::RANK_NONE, .address = 0x44CEA0},
            {.key = Text::MENU_NO_REPLAY, .address = 0x44D660},
            {.key = Text::MENU_PASSWORD_NEEDED, .address = 0x44D86C},
            {.key = Text::MENU_STAGE_NEEDED, .address = 0x44D89C},
            {.key = Text::MENU_STAGE_NUMBER, .address = 0x44D8D8},
            {.key = Text::MENU_STAGE_HELP, .address = 0x44D8E4},
            {.key = Text::MENU_START, .address = 0x44D914},
            {.key = Text::MENU_MODE_EXIT, .address = 0x44D940},
            {.key = Text::MENU_MODE_SETTING, .address = 0x44D948},
            {.key = Text::MENU_MODE_REPLAY, .address = 0x44D950},
            {.key = Text::MENU_MODE_PRACTICE, .address = 0x44D958},
            {.key = Text::MENU_MODE_RACING, .address = 0x44D964},
            {.key = Text::MENU_MODE_HELP, .address = 0x44D96C},
            {.key = Text::MENU_MACHINE_HELP, .address = 0x44D9FC},
            {.key = Text::MACHINE_1, .address = 0x44D9F4},
            {.key = Text::MACHINE_2, .address = 0x44D9EC},
            {.key = Text::MACHINE_3, .address = 0x44D9E4},
            {.key = Text::MACHINE_4, .address = 0x44D9DC},
            {.key = Text::MACHINE_5, .address = 0x44D9D4},
            {.key = Text::MACHINE_6, .address = 0x44D9CC},
            {.key = Text::MACHINE_7, .address = 0x44D9C4},
            {.key = Text::MACHINE_8, .address = 0x44D9BC},
            {.key = Text::MACHINE_SPEED, .address = 0x44D9B4},
            {.key = Text::MACHINE_STEER, .address = 0x44D9AC},
            {.key = Text::MACHINE_JUMP, .address = 0x44D9A4},
            {.key = Text::OPTION_RESTART, .address = 0x44D698},
            {.key = Text::OPTION_SCREEN_320, .address = 0x44D6C4},
            {.key = Text::OPTION_SCREEN_640, .address = 0x44D6CC},
            {.key = Text::OPTION_SCREEN_800, .address = 0x44D6D4},
            {.key = Text::OPTION_SCREEN, .address = 0x44D6DC},
            {.key = Text::OPTION_GRAPHICS_LIGHT, .address = 0x44D6E8},
            {.key = Text::OPTION_GRAPHICS_OBJECTS, .address = 0x44D6EC},
            {.key = Text::OPTION_GRAPHICS_SKY, .address = 0x44D6F0},
            {.key = Text::OPTION_GRAPHICS_OBJECTS_LIGHT, .address = 0x44D6F4},
            {.key = Text::OPTION_GRAPHICS_SKY_LIGHT, .address = 0x44D6FC},
            {.key = Text::OPTION_GRAPHICS_SKY_OBJECTS, .address = 0x44D704},
            {.key = Text::OPTION_GRAPHICS_ALL, .address = 0x44D70C},
            {.key = Text::OPTION_GRAPHICS, .address = 0x44D718},
            {.key = Text::OPTION_OFF, .address = 0x44D720},
            {.key = Text::OPTION_SOUND_EFFECTS, .address = 0x44D724},
            {.key = Text::OPTION_SOUND_MUSIC, .address = 0x44D728},
            {.key = Text::OPTION_SOUND_ALL, .address = 0x44D72C},
            {.key = Text::OPTION_SOUND, .address = 0x44D734},
            {.key = Text::OPTION_CURSOR, .address = 0x44D73C},
            {.key = Text::OPTION_TITLE, .address = 0x44D740},
            {.key = Text::PASSWORD_TITLE, .address = 0x44D85C},
            {.key = Text::PASSWORD_LETTER_B, .address = 0x44D858},
            {.key = Text::PASSWORD_LETTER_C, .address = 0x44D854},
            {.key = Text::PASSWORD_LETTER_D, .address = 0x44D850},
            {.key = Text::PASSWORD_LETTER_E, .address = 0x44D84C},
            {.key = Text::PASSWORD_LETTER_F, .address = 0x44D848},
            {.key = Text::PASSWORD_ALREADY_GIVEN, .address = 0x44D800},
            {.key = Text::PASSWORD_RIGHT, .address = 0x44D7D0},
            {.key = Text::PASSWORD_WRONG, .address = 0x44D7A0},
            {.key = Text::PASSWORD_CURSOR, .address = 0x44D79C},
            {.key = Text::PASSWORD_HELP, .address = 0x44D750},
            {.key = Text::RACE_TRY_AGAIN, .address = 0x44CFDC},
            {.key = Text::RACE_NEXT_STAGE, .address = 0x44D150},
            {.key = Text::RACE_LAP_TIME, .address = 0x44D260},
            {.key = Text::RACE_LAP_TIME_ZERO, .address = 0x44D26C},
            {.key = Text::RACE_REPLAY, .address = 0x44D278},
            {.key = Text::RACE_BEST_LAP, .address = 0x44D280},
            {.key = Text::RACE_BEST_LAP_ZERO, .address = 0x44D290},
            {.key = Text::RACE_BEST_TIME, .address = 0x44D2A0},
            {.key = Text::RACE_BEST_TIME_ZERO, .address = 0x44D2B4},
            {.key = Text::RACE_STAGE, .address = 0x44D2C8},
            {.key = Text::PAUSE_RETURN_SELECTED, .address = 0x44CFE8},
            {.key = Text::PAUSE_RETURN, .address = 0x44D01C},
            {.key = Text::PAUSE_CONTINUE_GAME, .address = 0x44D028},
            {.key = Text::PAUSE_CONTINUE_GAME_SELECTED, .address = 0x44D038},
            {.key = Text::PAUSE_CONTINUE_REPLAY, .address = 0x44D04C},
            {.key = Text::PAUSE_CONTINUE_REPLAY_SELECTED, .address = 0x44D05C},
            {.key = Text::PAUSE_TITLE, .address = 0x44D0C0},
            {.key = Text::RESULT_POSITION_VALUE, .address = 0x44D208},
            {.key = Text::RESULT_POSITION, .address = 0x44D20C},
            {.key = Text::RESULT_BEST_LAP, .address = 0x44D218},
            {.key = Text::RESULT_TIME, .address = 0x44D224},
            {.key = Text::RESULT_TIME_ZERO, .address = 0x44D22C},
            {.key = Text::RESULT_NEW_TIME, .address = 0x44D234},
            {.key = Text::RESULT_NEW_TIME_ZERO, .address = 0x44D240},
            {.key = Text::RESULT_TOTAL_TIME, .address = 0x44D24C},
            {.key = Text::RESULT_TITLE, .address = 0x44D258},
            {.key = Text::SAVE_NO_SELECTED, .address = 0x44D160},
            {.key = Text::SAVE_NO, .address = 0x44D18C},
            {.key = Text::SAVE_YES, .address = 0x44D198},
            {.key = Text::SAVE_YES_SELECTED, .address = 0x44D1A4},
            {.key = Text::SAVE_QUESTION, .address = 0x44D1D0},
            {.key = Text::TRIAL_END_LINE_1, .address = 0x44D0E8},
            {.key = Text::TRIAL_END_LINE_2, .address = 0x44D0C8},
            {.key = Text::START_LOADING, .address = 0x44D410},
            {.key = Text::START_WAIT, .address = 0x44D400},
        },
    };

  }  // namespace

  GameText ReadTexts(const ProgramMemory& program) {
    std::array<std::string, TEXT_COUNT> texts;
    for (const Place& place : PLACES) {
      texts.at(static_cast<std::size_t>(place.key)) =
          program.ReadText(place.address);
    }
    return GameText(std::move(texts));
  }

}  // namespace ace::assets::extractor
