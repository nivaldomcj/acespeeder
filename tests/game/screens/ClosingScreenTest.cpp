// What the closing shows without the credits, which only our game has. With
// them it is compared with the original's in ScreenReferenceTest.cpp.
#include "game/GamePlayer.hpp"
#include "game/screens/ClosingScreen.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <set>

using ace::game::ClosingScreen;
using ace::game::Control;
using ace::game::Controls;
using ace::game::ControlSet;
using ace::game::Rank;
using ace::tests::TicksUntilOver;
using Card = ace::game::ClosingScreen::Card;
using Kind = ace::game::ClosingScreen::Kind;

namespace {

  // How long it goes on when nobody presses anything: 9 seconds.
  constexpr int WHOLE = 274;
  // The first tick in which the button ends it.
  constexpr int SEEN = 85;
  // From the button to the end.
  constexpr int REST = 62;

  int LengthOf(Kind kind, int pressAt = -1) {
    ClosingScreen closing(Rank::B, kind);
    return TicksUntilOver(
        [&](const Controls& controls) { return closing.Advance(controls); },
        pressAt);
  }

}  // namespace

TEST_CASE("without the credits the closing shows only the rank") {
  ClosingScreen closing(Rank::B, Kind::RANK);
  CHECK(!closing.ShowsCredits());
  CHECK(closing.StageRank() == Rank::B);
  std::set<Card> cards;
  int bright = 0;
  int sounds = 0;
  float last = 0.0f;
  const Controls none;
  for (bool isOver = false; !isOver;) {
    isOver = closing.Advance(none);
    float brightness = 0.0f;
    if (const auto shown = closing.CardShown()) {
      cards.insert(shown->card);
      brightness = shown->brightness;
    }
    // It comes and goes without a jump.
    CHECK(std::abs(brightness - last) < 0.03f);
    last = brightness;
    bright += brightness == 1.0f ? 1 : 0;
    sounds += closing.SoundsRank() ? 1 : 0;
  }
  CHECK(cards == std::set{Card::RANK});
  // Long enough to be read: more than 4 seconds.
  CHECK(bright > 121);
  CHECK(sounds == 1);
  // The doors are shut, and the card is gone.
  CHECK(closing.DoorsAhead().AreShown());
  CHECK(last == 0.0f);
  CHECK(LengthOf(Kind::RANK) == WHOLE);
}

TEST_CASE("the button ends the closing once the rank is there") {
  CHECK(LengthOf(Kind::RANK, SEEN) == SEEN + REST);
  CHECK(LengthOf(Kind::RANK, SEEN + 50) == SEEN + 50 + REST);
  // Not before: who presses through the results still sees it.
  CHECK(LengthOf(Kind::RANK, SEEN - 1) == WHOLE);
  CHECK(LengthOf(Kind::RANK, 0) == WHOLE);
  // The doors are closing already: it doesn't take longer for it.
  CHECK(LengthOf(Kind::RANK, WHOLE - 20) == WHOLE);
}

TEST_CASE("the button has to be let go of before it ends the closing") {
  ClosingScreen closing(Rank::B, Kind::RANK);
  Controls controls;
  int ticks = 0;
  for (bool isOver = false; !isOver; ++ticks) {
    controls.Advance({Control::BUTTON});
    isOver = closing.Advance(controls);
  }
  CHECK(ticks == WHOLE);
}

TEST_CASE("the rank fades as the button ends the closing") {
  ClosingScreen closing(Rank::B, Kind::RANK);
  Controls controls;
  float last = 0.0f;
  int tick = 0;
  for (bool isOver = false; !isOver; ++tick) {
    controls.Advance(tick == SEEN + 10 ? ControlSet{Control::BUTTON}
                                       : ControlSet{});
    isOver = closing.Advance(controls);
    const auto shown = closing.CardShown();
    const float brightness = shown ? shown->brightness : 0.0f;
    CHECK(std::abs(brightness - last) < 0.03f);
    last = brightness;
  }
  CHECK(last == 0.0f);
  CHECK(closing.DoorsAhead().AreShown());
}

TEST_CASE("the button doesn't end the credits") {
  CHECK(ClosingScreen(Rank::B).ShowsCredits());
  const int whole = LengthOf(Kind::CREDITS);
  CHECK(LengthOf(Kind::CREDITS, 100) == whole);
  CHECK(LengthOf(Kind::CREDITS, 1300) == whole);
}
