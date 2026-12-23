// How long the screens last, against the original's and 2 ticks either way.
// FeelTest.cpp has the rows of the feel list.
#include "game/GamePlayer.hpp"
#include "game/MadeCourse.hpp"
#include "game/screens/ClosingScreen.hpp"
#include "game/screens/CourseDemoScreen.hpp"
#include "game/screens/OpeningScreen.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdlib>

using ace::game::ClosingScreen;
using ace::game::Control;
using ace::game::Controls;
using ace::game::CourseDemoScreen;
using ace::game::OpeningScreen;
using ace::tests::TicksUntilOver;

namespace {

  bool Near(int ticks, int original) {
    return std::abs(ticks - original) <= 2;
  }

}  // namespace

TEST_CASE("the opening can't be skipped early, nor near its end") {
  const auto length = [](int pressAt) {
    OpeningScreen opening;
    return TicksUntilOver([&](const Controls& c) { return opening.Advance(c); },
                          pressAt);
  };
  CHECK(Near(length(50), 1382));
  CHECK(Near(length(1200), 1382));
}

TEST_CASE("skipping the opening shows its last part at once") {
  OpeningScreen opening;
  Controls controls;
  const auto flies = [&opening] {
    return std::ranges::any_of(
        opening.Models().Now(), [](const ace::game::Prop& prop) {
          return prop.kind == ace::game::PropKind::OPENING_GROUND;
        });
  };
  for (int tick = 0; tick < 100; ++tick) {
    controls.Advance({});
    static_cast<void>(opening.Advance(controls));
  }
  REQUIRE(flies());
  controls.Advance({Control::BUTTON});
  static_cast<void>(opening.Advance(controls));
  CHECK(!flies());
  // It is a cut: the picture doesn't glide there.
  CHECK(opening.Camera().At(0.0f) == opening.Camera().Now());
}

TEST_CASE("the closing sequence lasts as long as the original's") {
  ClosingScreen closing;
  CHECK(Near(
      TicksUntilOver([&](const Controls& c) { return closing.Advance(c); }),
      1636));
}

TEST_CASE("the course demo's last part can't be cut short") {
  const ace::game::Course course = ace::tests::RingCourse();
  CourseDemoScreen demo(course);
  CHECK(Near(
      TicksUntilOver([&](const Controls& c) { return demo.Advance(course, c); },
                     1850),
      2063));
}
