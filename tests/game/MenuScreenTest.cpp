#include "game/MenuScreen.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <optional>

using ace::game::Control;
using ace::game::Controls;
using ace::game::ControlSet;
using ace::game::CourseNumber;
using ace::game::CourseSet;
using ace::game::MenuScreen;
using ace::game::RaceMode;
using ace::game::RaceSetup;
using ace::game::Rank;
using ace::game::SaveData;

namespace {

  class OpenMenu {
  public:
    explicit OpenMenu(const RaceSetup& setup = {},
                      const CourseSet& replays = {}, const SaveData& save = {})
        : menu(setup), replays(replays), save(save) {}

    std::optional<MenuScreen::End> Tick(const ControlSet& held = {}) {
      controls.Advance(held);
      return menu.Advance(controls, replays, save);
    }

    // Presses the button, and waits for the menu to close.
    std::optional<MenuScreen::End> Start() {
      Press(Control::BUTTON);
      std::optional<MenuScreen::End> end;
      for (int i = 0; i < 100 && !end; ++i) {
        end = Tick();
      }
      return end;
    }

    void Press(Control control) {
      Tick({control});
      Tick();
    }

    void Wait(int ticks) {
      for (int i = 0; i < ticks; ++i) {
        REQUIRE(!Tick().has_value());
      }
    }

    [[nodiscard]] const MenuScreen& Menu() const {
      return menu;
    }

  private:
    MenuScreen menu;
    CourseSet replays;
    SaveData save;
    Controls controls;
  };

}  // namespace

TEST_CASE("the title takes a fresh press once 31 ticks have gone by") {
  OpenMenu early;
  early.Wait(30);
  early.Press(Control::BUTTON);
  CHECK(early.Menu().IsTitle());

  OpenMenu held;
  for (int i = 0; i < 50; ++i) {
    held.Tick({Control::BUTTON});
  }
  CHECK(held.Menu().IsTitle());

  OpenMenu late;
  late.Wait(31);
  late.Press(Control::BUTTON);
  CHECK(!late.Menu().IsTitle());
}

TEST_CASE("the menu's choices and courses go around in a circle") {
  OpenMenu open;
  open.Wait(31);
  open.Press(Control::BUTTON);
  open.Press(Control::UP);
  CHECK(open.Menu().Chosen() == MenuScreen::Choice::EXIT);
  open.Press(Control::DOWN);
  open.Press(Control::DOWN);
  CHECK(open.Menu().Chosen() == MenuScreen::Choice::PRACTICE);
  open.Press(Control::LEFT);
  CHECK(open.Menu().Setup().course == CourseNumber{.stage = 5, .course = 5});
  open.Press(Control::RIGHT);
  CHECK(open.Menu().Setup().course == CourseNumber{});
  open.Press(Control::BACK);
  CHECK(open.Menu().IsTitle());
}

TEST_CASE("the menu starts with the last race's choice") {
  const OpenMenu open({
      .mode = RaceMode::PRACTICE,
      .course = {.stage = 2, .course = 4},
      .machine = 3,
      .retries = 1,
      .power = 20.0f,
  });
  // A new race has all its retries and power again.
  CHECK(open.Menu().Setup() == RaceSetup{.mode = RaceMode::PRACTICE,
                                         .course = {.stage = 2, .course = 4},
                                         .machine = 3});
}

TEST_CASE("only a course with a replay can be replayed") {
  CourseSet replays;
  replays.set(1);
  OpenMenu open({.mode = RaceMode::REPLAY}, replays);
  open.Wait(31);
  open.Press(Control::BUTTON);
  open.Press(Control::BUTTON);
  open.Wait(100);
  open.Press(Control::RIGHT);
  CHECK(open.Start() == MenuScreen::End::RACE);
}

TEST_CASE("Racing and Practice take a stage once the one before has a rank") {
  const RaceMode mode = GENERATE(RaceMode::RACING, RaceMode::PRACTICE);
  SaveData save;
  const auto isTaken = [&](int stage) {
    OpenMenu open({.mode = mode, .course = {.stage = stage}}, {}, save);
    open.Wait(31);
    open.Press(Control::BUTTON);
    return open.Start() == MenuScreen::End::RACE;
  };
  CHECK(isTaken(0));
  CHECK(!isTaken(1));
  save.bestRanks.at(0) = Rank::F;
  CHECK(isTaken(1));
  CHECK(!isTaken(2));
  // Replay takes any course with a replay.
  CourseSet replays;
  replays.set(35);
  OpenMenu replay(
      {.mode = RaceMode::REPLAY, .course = {.stage = 5, .course = 5}}, replays);
  replay.Wait(31);
  replay.Press(Control::BUTTON);
  CHECK(replay.Start() == MenuScreen::End::RACE);
}
