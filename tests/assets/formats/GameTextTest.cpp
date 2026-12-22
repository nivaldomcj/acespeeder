#include "MadeTexts.hpp"
#include "assets/files/DataError.hpp"
#include "assets/formats/GameText.hpp"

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
using ace::tests::MadeTexts;
using Catch::Matchers::ContainsSubstring;

namespace {

  constexpr std::size_t Index(Text key) {
    return static_cast<std::size_t>(key);
  }

}  // namespace

TEST_CASE("the texts read back as they were written") {
  const GameText texts(MadeTexts());
  const GameText read = GameText::Read(texts.Write(), "texts.txt");
  CHECK(read.Get(Text::GAME_NAME) == "text 0");
  CHECK(read.Get(Text::RACE_STAGE) == texts.Get(Text::RACE_STAGE));
  // The first equals sign parts the key from the text.
  auto with = MadeTexts();
  with.at(Index(Text::GAME_NAME)) = "one = more";
  CHECK(GameText::Read(GameText(with).Write(), "texts.txt")
            .Get(Text::GAME_NAME) == "one = more");
  CHECK(read.Write() == texts.Write());
}

TEST_CASE("numbers go into a text") {
  const GameText texts(MadeTexts());
  CHECK(
      texts.Get(Text::RESULT_TIME, std::array{71, 5}).ends_with(" in 71. 5 s"));
  CHECK(texts.Get(Text::RESULT_TIME, std::array{0, 123})
            .ends_with(" in 0.123 s"));
  CHECK(texts.Get(Text::RESULT_POSITION_VALUE, std::array{8})
            .ends_with(" no. 8"));
  CHECK(texts.Get(Text::GAME_NAME, {}) == "text 0");
  CHECK_THROWS_AS(texts.Get(Text::RESULT_TIME, std::array{1}),
                  std::invalid_argument);
}

TEST_CASE("a text that does not fit its use is refused") {
  const auto with = [](Text key, std::string_view text) {
    auto texts = MadeTexts();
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
  const std::string file = GameText(MadeTexts()).Write();
  CHECK_THROWS_WITH(GameText::Read("# note\nNO_KEY=x\n", "t.txt"),
                    ContainsSubstring("t.txt, line 2"));
  CHECK_THROWS_WITH(GameText::Read("", "t.txt"),
                    ContainsSubstring("GAME_NAME"));
  CHECK_THROWS_AS(GameText::Read(file + "GAME_NAME=again\n", "t"), DataError);
  CHECK_THROWS_AS(GameText::Read(file + "no equals sign\n", "t"), DataError);
}
