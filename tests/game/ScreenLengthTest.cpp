// How long the screens last, against the original's (docs/original.md,
// Feel: 2 ticks either way).
#include "MadeCourse.hpp"
#include "game/ClosingScreen.hpp"
#include "game/CourseDemoScreen.hpp"
#include "game/MenuScreen.hpp"
#include "game/OpeningScreen.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdlib>
#include <functional>

using ace::game::ClosingScreen;
using ace::game::Control;
using ace::game::Controls;
using ace::game::CourseDemoScreen;
using ace::game::MenuScreen;
using ace::game::OpeningScreen;

namespace {

  bool Near(int ticks, int original) {
    return std::abs(ticks - original) <= 2;
  }

  // Counts the ticks until a screen is over, with the button pressed in one
  // of them (none: -1).
  int Length(const std::function<bool(const Controls&)>& advance,
             int pressAt = -1) {
    Controls controls;
    for (int tick = 0; tick < 10'000; ++tick) {
      controls.Advance(tick == pressAt ? ace::game::ControlSet{Control::BUTTON}
                                       : ace::game::ControlSet{});
      if (advance(controls)) {
        return tick + 1;
      }
    }
    return 0;
  }

}  // namespace

TEST_CASE("the opening lasts as long as the original's") {
  const auto length = [](int pressAt) {
    OpeningScreen opening;
    return Length([&](const Controls& c) { return opening.Advance(c); },
                  pressAt);
  };
  CHECK(Near(length(-1), 1382));
  // Too early to skip; then to its last 210 ticks; then too late.
  CHECK(Near(length(50), 1382));
  CHECK(Near(length(100), 100 + 210));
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
  CHECK(Near(Length([&](const Controls&) { return closing.Advance(); }), 1636));
}

TEST_CASE("the course demo lasts as long as the original's") {
  const ace::game::Course course = ace::tests::RingCourse();
  const auto length = [&](int pressAt) {
    CourseDemoScreen demo(course);
    return Length([&](const Controls& c) { return demo.Advance(course, c); },
                  pressAt);
  };
  CHECK(Near(length(-1), 2063));
  CHECK(Near(length(500), 500 + 61));
  // Its last part can't be cut short.
  CHECK(Near(length(1850), 2063));
}

TEST_CASE("the title waits as long as the original's") {
  MenuScreen menu;
  ace::game::SaveData save;
  CHECK(Near(Length([&](const Controls& c) {
               return menu.Advance(c, {}, save) == MenuScreen::Event::ATTRACT;
             }),
             // With the doors' first opening.
             19 + 304 + 61));
}
