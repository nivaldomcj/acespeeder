#pragma once

#include "assets/formats/GameText.hpp"

#include <array>
#include <cstddef>
#include <string>

namespace ace::tests {

  // Texts of our own, each another one, with number marks where the game
  // needs them.
  inline std::array<std::string, assets::TEXT_COUNT> MadeTexts() {
    using assets::Text;
    std::array<std::string, assets::TEXT_COUNT> texts;
    for (std::size_t i = 0; i < texts.size(); ++i) {
      texts.at(i) = "text " + std::to_string(i);
    }
    for (const Text key : {
             Text::RESULT_TIME,
             Text::RESULT_TIME_ZERO,
             Text::RESULT_NEW_TIME,
             Text::RESULT_NEW_TIME_ZERO,
             Text::RACE_LAP_TIME,
             Text::RACE_LAP_TIME_ZERO,
             Text::RACE_BEST_LAP,
             Text::RACE_BEST_LAP_ZERO,
             Text::RACE_BEST_TIME,
             Text::RACE_BEST_TIME_ZERO,
             Text::RACE_STAGE,
         }) {
      texts.at(static_cast<std::size_t>(key)) += " in %d.%2d s";
    }
    for (const Text key : {
             Text::RESULT_POSITION_VALUE,
             Text::MENU_STAGE_NEEDED,
             Text::MENU_STAGE_NUMBER,
         }) {
      texts.at(static_cast<std::size_t>(key)) += " no. %d";
    }
    return texts;
  }

}  // namespace ace::tests
