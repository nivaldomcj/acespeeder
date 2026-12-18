#include "GamePlayer.hpp"
#include "MadeCourse.hpp"
#include "game/Game.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstdlib>
#include <variant>
#include <vector>

using ace::game::ClosingScreen;
using ace::game::Control;
using ace::game::ControlSet;
using ace::game::CourseDemoScreen;
using ace::game::CourseNumber;
using ace::game::CourseSet;
using ace::game::ExitScreen;
using ace::game::Game;
using ace::game::MenuScreen;
using ace::game::OpeningScreen;
using ace::game::RaceMode;
using ace::game::RaceScreen;

namespace {

  // Plays a game on made-up courses and remembers which ones it asked for.
  class Player {
  public:
    explicit Player(const CourseSet& replays = CourseSet{}.set())
        : game(7, replays) {}

    void Tick(const ControlSet& held = {}) {
      game.Advance(held);
      if (const auto number = game.NeededCourse()) {
        asked.push_back(*number);
        game.GiveCourse(ace::tests::WideRing());
      }
    }

    void Press(Control control) {
      Tick({control});
      Tick();
    }

    template <typename Screen>
    [[nodiscard]] bool IsOn() const {
      return std::holds_alternative<Screen>(game.CurrentScreen());
    }

    // Leaves the controls alone until this screen comes.
    template <typename Screen>
    void WaitFor() {
      constexpr int LONGEST = 5000;
      for (int i = 0; !IsOn<Screen>(); ++i) {
        REQUIRE(i < LONGEST);
        Tick();
      }
    }

    // From the opening or the title to the menu's choices.
    void OpenMenu() {
      WaitFor<MenuScreen>();
      for (int i = 0; i < 40; ++i) {
        Tick();
      }
      Press(Control::BUTTON);
    }

    // Starts a race from the menu's choices; they begin with Racing.
    void StartRace(int choicesDown, int coursesRight = 0) {
      for (int i = 0; i < choicesDown; ++i) {
        Press(Control::DOWN);
      }
      for (int i = 0; i < coursesRight; ++i) {
        Press(Control::RIGHT);
      }
      Press(Control::BUTTON);
      WaitFor<RaceScreen>();
    }

    // Waits while the cars drive themselves to the start line.
    void FlyBy() {
      constexpr int LONGEST = 1000;
      for (int tick = 0;
           IsOn<RaceScreen>() &&
           std::get<RaceScreen>(game.CurrentScreen()).IsFlyingBy();
           ++tick) {
        REQUIRE(tick < LONGEST);
        Tick();
      }
    }

    // Drives the race to its end.
    void FinishRace() {
      constexpr int LONGEST = 1000;
      FlyBy();
      const CourseNumber course = game.Setup().course;
      for (int tick = 0; IsOn<RaceScreen>() && game.Setup().course == course;
           ++tick) {
        REQUIRE(tick < LONGEST);
        Tick(ace::tests::AroundTheRing(tick));
      }
      Tick();
    }

    [[nodiscard]] const Game& Played() const {
      return game;
    }

    [[nodiscard]] const std::vector<CourseNumber>& Asked() const {
      return asked;
    }

  private:
    Game game;
    std::vector<CourseNumber> asked;
  };

  constexpr int PRACTICE = 1;
  constexpr int REPLAY = 2;
  constexpr int EXIT = 3;

}  // namespace

TEST_CASE("the game starts with the opening, and the menu follows") {
  Player player;
  CHECK(player.IsOn<OpeningScreen>());
  player.WaitFor<MenuScreen>();
}

TEST_CASE("the menu leads out of the game") {
  Player player;
  player.OpenMenu();
  for (int i = 0; i < EXIT; ++i) {
    player.Press(Control::DOWN);
  }
  player.Press(Control::BUTTON);
  player.WaitFor<ExitScreen>();
  // There is nothing after it.
  player.Press(Control::BUTTON);
  CHECK(player.IsOn<ExitScreen>());
}

TEST_CASE("a race waits for its course") {
  Game game(1);
  const auto run = [&](int ticks, const ControlSet& held) {
    for (int i = 0; i < ticks; ++i) {
      game.Advance(held);
    }
  };
  run(1400, {});
  run(1, {Control::BUTTON});
  run(1, {});
  run(1, {Control::BUTTON});
  CHECK_FALSE(game.NeededCourse().has_value());
  run(100, {});
  CHECK(game.NeededCourse() == CourseNumber{});
  // Time stands still and the menu stays until the course comes.
  const auto before = game.StateFingerprint();
  run(10, {Control::BUTTON});
  CHECK(game.StateFingerprint() == before);
  CHECK(std::holds_alternative<MenuScreen>(game.CurrentScreen()));
  game.GiveCourse(ace::tests::WideRing());
  CHECK_FALSE(game.NeededCourse().has_value());
  CHECK(std::holds_alternative<RaceScreen>(game.CurrentScreen()));
}

TEST_CASE("Racing runs a stage's six courses, then the closing sequence") {
  Player player;
  player.OpenMenu();
  // Course 2-3 is chosen: the stage starts with its first one all the same.
  player.StartRace(0, 8);
  CHECK(player.Played().Setup().mode == RaceMode::RACING);
  for (int course = 0; course < 6; ++course) {
    REQUIRE(player.IsOn<RaceScreen>());
    CHECK(player.Played().Setup().course ==
          CourseNumber{.stage = 1, .course = course});
    player.FinishRace();
  }
  CHECK(player.Asked().size() == 6);
  CHECK(player.IsOn<ClosingScreen>());
  player.WaitFor<OpeningScreen>();
}

TEST_CASE("a race that fails in Racing is run again, five times") {
  Player player;
  player.OpenMenu();
  player.StartRace(0);
  player.FinishRace();
  const CourseNumber second{.course = 1};
  for (int retries = 5; retries >= 0; --retries) {
    REQUIRE(player.IsOn<RaceScreen>());
    CHECK(player.Played().Setup().course == second);
    CHECK(player.Played().Setup().retries == retries);
    // The time runs out: 60 seconds x 1.5, and 2 more.
    player.FlyBy();
    int ticks = 0;
    while (player.IsOn<RaceScreen>() &&
           player.Played().Setup().retries == retries) {
      player.Tick();
      ++ticks;
    }
    CHECK(std::abs(ticks - 2788) <= 2);
  }
  CHECK(player.IsOn<MenuScreen>());
  // The same course is not loaded again.
  CHECK(player.Asked() == std::vector<CourseNumber>{{}, second});
}

TEST_CASE("Practice and Replay go back to the menu, however they end") {
  const int choice = GENERATE(PRACTICE, REPLAY);
  CAPTURE(choice);
  Player player;
  player.OpenMenu();
  player.StartRace(choice, 8);
  CHECK(player.Played().Setup().mode ==
        (choice == PRACTICE ? RaceMode::PRACTICE : RaceMode::REPLAY));
  CHECK(player.Played().Setup().course ==
        CourseNumber{.stage = 1, .course = 2});
  SECTION("finished") {
    if (choice == PRACTICE) {
      player.FinishRace();
    } else {
      // Nothing is played back yet: the car drives itself to the end.
      player.WaitFor<MenuScreen>();
    }
  }
  SECTION("quit") {
    player.Press(Control::BACK);
  }
  SECTION("failed, or left with the button") {
    if (choice == PRACTICE) {
      player.FlyBy();
      for (int i = 0; i < 2800; ++i) {
        player.Tick();
      }
    } else {
      player.Press(Control::BUTTON);
    }
  }
  CHECK(player.IsOn<MenuScreen>());
}

TEST_CASE("quitting a race in Racing goes back to the menu") {
  Player player;
  player.OpenMenu();
  player.StartRace(0);
  player.Press(Control::BACK);
  CHECK(player.IsOn<MenuScreen>());
}

TEST_CASE("the menu left alone shows a course demo, then a replay") {
  Player player;
  player.WaitFor<MenuScreen>();
  player.WaitFor<CourseDemoScreen>();
  CHECK(player.Played().Setup().course == CourseNumber{});
  player.WaitFor<MenuScreen>();
  player.WaitFor<RaceScreen>();
  CHECK(player.Played().Setup().mode == RaceMode::REPLAY);
  CHECK(player.Played().Setup().course != CourseNumber{});
}

TEST_CASE("without replays the menu left alone shows only course demos") {
  Player player{CourseSet{}};
  for (int turn = 0; turn < 3; ++turn) {
    player.WaitFor<MenuScreen>();
    while (player.IsOn<MenuScreen>()) {
      player.Tick();
    }
    REQUIRE(player.IsOn<CourseDemoScreen>());
  }
}

TEST_CASE("the fingerprint tells apart what will go another way") {
  // The replays decide what the attract mode shows.
  const Game without(1);
  const Game with(1, CourseSet{}.set());
  CHECK(without.StateFingerprint() != with.StateFingerprint());
  CHECK(without.StateFingerprint() == Game(1).StateFingerprint());
}
