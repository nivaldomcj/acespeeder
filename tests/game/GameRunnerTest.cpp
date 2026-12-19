#include "MadeCourse.hpp"
#include "game/GameRunner.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <chrono>
#include <optional>
#include <variant>

using ace::game::Control;
using ace::game::ControlSet;
using ace::game::CourseNumber;
using ace::game::Game;
using ace::game::GameRunner;
using ace::game::MenuScreen;
using ace::game::RaceScreen;
using ace::game::Replay;
using std::chrono::milliseconds;

namespace {

  // Counts what the runner asks for.
  struct Asked {
    int controls = 0;
    int courses = 0;
    int replays = 0;
    // What to bring when a replay is asked for.
    std::optional<Replay> replay;
    // Held in the next tick.
    ControlSet next;

    bool Advance(GameRunner& runner, Game& game, milliseconds time) {
      return runner.Advance(
          game, time,
          [this] {
            ++controls;
            const ControlSet held = next;
            next = {};
            return held;
          },
          [this](const CourseNumber& /*number*/) {
            ++courses;
            return ace::tests::RingCourse();
          },
          [this](const CourseNumber& /*number*/) {
            ++replays;
            return replay;
          });
    }
  };

}  // namespace

TEST_CASE("the runner asks for the controls once for each 33 ms") {
  Game game(1);
  GameRunner runner;
  Asked asked;
  CHECK(!asked.Advance(runner, game, milliseconds{32}));
  CHECK(asked.controls == 0);
  asked.Advance(runner, game, milliseconds{1 + 33 + 11});
  CHECK(asked.controls == 2);
  CHECK(runner.Fraction() > 0.33f);
  CHECK(runner.Fraction() < 0.34f);
  // After a stall only five.
  asked.Advance(runner, game, milliseconds{10'000});
  CHECK(asked.controls == 7);
}

TEST_CASE("loading a course drops the time still owed") {
  Game game(1);
  GameRunner runner;
  Asked asked;
  while (!std::holds_alternative<MenuScreen>(game.CurrentScreen())) {
    asked.Advance(runner, game, milliseconds{33});
  }
  for (int i = 0; i < 40; ++i) {
    asked.Advance(runner, game, milliseconds{33});
  }
  // Opens the menu, then starts its first race.
  asked.next = {Control::BUTTON};
  asked.Advance(runner, game, milliseconds{33 * 2});
  asked.next = {Control::BUTTON};
  bool hasLoaded = false;
  int frames = 0;
  while (!hasLoaded) {
    REQUIRE(frames < 30);
    hasLoaded = asked.Advance(runner, game, milliseconds{33 * 4 + 5});
    ++frames;
  }
  CHECK(asked.courses == 1);
  // The race has not begun to run, and no part of a tick is left.
  REQUIRE(std::holds_alternative<RaceScreen>(game.CurrentScreen()));
  CHECK(std::get<RaceScreen>(game.CurrentScreen()).Ticks() == 0);
  CHECK(runner.Fraction() == 0.0f);
}

TEST_CASE("loading a replay drops the time still owed too") {
  const bool isThere = GENERATE(true, false);
  Game game(1, ace::game::CourseSet{}.set());
  GameRunner runner;
  Asked asked;
  if (isThere) {
    asked.replay = Replay{.machine = 2, .ticks = {{}}};
  }
  // Left alone, the menu shows a course demo, then a replay.
  bool hasLoaded = false;
  for (int frame = 0; asked.replays == 0; ++frame) {
    REQUIRE(frame < 2000);
    hasLoaded = asked.Advance(runner, game, milliseconds{33 * 4 + 5});
  }
  CHECK(hasLoaded);
  CHECK(runner.Fraction() == 0.0f);
  // Without the replay its course isn't loaded either.
  CHECK(asked.courses == (isThere ? 2 : 1));
  CHECK(std::holds_alternative<RaceScreen>(game.CurrentScreen()) == isThere);
  CHECK(std::holds_alternative<MenuScreen>(game.CurrentScreen()) == !isThere);
}
