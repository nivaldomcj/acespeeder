#include "assets/DataError.hpp"
#include "assets/GameText.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>

using ace::assets::DataError;
using ace::assets::GameText;
using ace::assets::Text;
using ace::assets::TEXT_COUNT;
using Catch::Matchers::ContainsSubstring;

namespace {

  constexpr std::size_t Index(Text key) {
    return static_cast<std::size_t>(key);
  }

  // Texts of our own, with number marks where the game needs them.
  std::array<std::string, TEXT_COUNT> OwnTexts() {
    std::array<std::string, TEXT_COUNT> texts;
    texts.fill("plain = text");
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
      texts.at(Index(key)) = "in %d.%2d s";
    }
    for (const Text key : {
             Text::RESULT_POSITION_VALUE,
             Text::MENU_STAGE_NEEDED,
             Text::MENU_STAGE_NUMBER,
         }) {
      texts.at(Index(key)) = "no. %d";
    }
    return texts;
  }

}  // namespace

TEST_CASE("the texts read back as they were written") {
  const GameText texts(OwnTexts());
  const GameText read = GameText::Read(texts.Write(), "texts.txt");
  CHECK(read.Get(Text::GAME_NAME) == "plain = text");
  CHECK(read.Get(Text::RACE_STAGE) == "in %d.%2d s");
  CHECK(read.Write() == texts.Write());
}

TEST_CASE("numbers go into a text") {
  const GameText texts(OwnTexts());
  CHECK(texts.Get(Text::RESULT_TIME, std::array{71, 5}) == "in 71. 5 s");
  CHECK(texts.Get(Text::RESULT_TIME, std::array{0, 123}) == "in 0.123 s");
  CHECK(texts.Get(Text::RESULT_POSITION_VALUE, std::array{8}) == "no. 8");
  CHECK(texts.Get(Text::GAME_NAME, {}) == "plain = text");
  CHECK_THROWS_AS(texts.Get(Text::RESULT_TIME, std::array{1}),
                  std::invalid_argument);
}

TEST_CASE("a text that does not fit its use is refused") {
  const auto with = [](Text key, std::string_view text) {
    auto texts = OwnTexts();
    texts.at(Index(key)) = text;
    return texts;
  };
  CHECK_THROWS_AS(GameText(with(Text::GAME_NAME, "")), DataError);
  CHECK_THROWS_AS(GameText(with(Text::GAME_NAME, "%d")), DataError);
  CHECK_THROWS_AS(GameText(with(Text::GAME_NAME, "\x83\x81")), DataError);
  CHECK_THROWS_AS(GameText(with(Text::RACE_STAGE, "%d")), DataError);
  CHECK_THROWS_AS(GameText(with(Text::RACE_STAGE, "%d %s")), DataError);
}

TEST_CASE("a damaged text file is refused, with the place") {
  const std::string file = GameText(OwnTexts()).Write();
  CHECK_THROWS_WITH(GameText::Read("# note\nNO_KEY=x\n", "t.txt"),
                    ContainsSubstring("t.txt, line 2"));
  CHECK_THROWS_WITH(GameText::Read("", "t.txt"),
                    ContainsSubstring("GAME_NAME"));
  CHECK_THROWS_AS(GameText::Read(file + "GAME_NAME=again\n", "t"), DataError);
  CHECK_THROWS_AS(GameText::Read(file + "no equals sign\n", "t"), DataError);
}
