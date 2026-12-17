#include "MadeCourse.hpp"
#include "game/GameRunner.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <variant>

using ace::game::Control;
using ace::game::ControlSet;
using ace::game::CourseNumber;
using ace::game::Game;
using ace::game::GameRunner;
using ace::game::MenuScreen;
using ace::game::RaceScreen;
using std::chrono::milliseconds;

namespace {

  // Counts what the runner asks for.
  struct Asked {
    int controls = 0;
    int courses = 0;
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
