#include "app/overlay/GlowingWords.hpp"
#include "game/OriginalCars.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

using ace::app::BigWord;
using ace::app::DemoName;
using ace::app::MachineBar;
using ace::app::SheetPart;
using ace::app::TitleName;
using ace::render::Rectangle;
using ace::tests::OriginalFile;
using Catch::Approx;
using Word = ace::game::RaceScreen::Word;

namespace {

  // The original rounds how wide and high a word is, and where it stands,
  // to whole units.
  bool IsNear(const Rectangle& ours, const Rectangle& theirs, float most) {
    return std::abs(ours.left - theirs.left) <= most &&
           std::abs(ours.top - theirs.top) <= most &&
           std::abs(ours.right - theirs.right) <= most &&
           std::abs(ours.bottom - theirs.bottom) <= most;
  }

  Rectangle ReadRectangle(OriginalFile& file, float size = 1.0f) {
    const float left = file.Float() * size;
    const float top = file.Float() * size;
    const float right = file.Float() * size;
    return {
        .left = left,
        .top = top,
        .right = right,
        .bottom = file.Float() * size,
    };
  }

  // By the numbers glow.py gives them.
  SheetPart Draw(int kind, float progress) {
    if (kind == 0) {
      return TitleName(progress);
    }
    if (kind == 1) {
      return DemoName(progress);
    }
    return BigWord({
        .word = static_cast<Word>(kind - 2),
        .progress = progress,
    });
  }

}  // namespace

// analysis/phase2/tracer/glow.py runs the original's own functions and writes
// down what they place.
TEST_CASE("the glowing words move as the original's") {
  OriginalFile file("glow.bin", "phase2/screens");
  constexpr float SHEET = 256.0f;
  int rows = 0;
  for (; !file.IsAtEnd(); ++rows) {
    const int kind = file.Int();
    const float progress = file.Float();
    CAPTURE(kind, progress);
    const SheetPart ours = Draw(kind, progress);
    const Rectangle to = ReadRectangle(file);
    const float brightness = file.Float();
    const Rectangle from = ReadRectangle(file, SHEET);
    // Where and how large are rounded each for itself.
    REQUIRE(IsNear(ours.to, to, 2.01f));
    REQUIRE(std::abs(ours.brightness - brightness) < 0.006f);
    REQUIRE(ours.from == from);
  }
  CHECK(rows == 9 * 201);
}

TEST_CASE("a machine's bar is as long as its value") {
  const SheetPart bar = MachineBar(2, 50);
  CHECK(bar.to ==
        Rectangle{
            .left = 385.0f, .top = 340.0f, .right = 435.0f, .bottom = 356.0f});
  CHECK(bar.lean == 5.0f);
  CHECK(MachineBar(0, 100).to.right == 485.0f);
  CHECK(MachineBar(0, 30).to.right == 415.0f);
}

TEST_CASE("the last word comes from outside, however wide the picture is") {
  const auto at = [](float progress, float margin) {
    return BigWord({.word = Word::CONGRATULATION, .progress = progress}, margin)
        .to;
  };
  for (const float margin : {0.0f, 107.0f, 256.0f}) {
    CAPTURE(margin);
    // Just outside at first, and in its place in the end.
    CHECK(at(0.0f, margin).left == Approx(640.0f + margin));
    CHECK(at(1.0f, margin) == at(1.0f, 0.0f));
  }
}
