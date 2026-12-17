#include "game/AttractMode.hpp"

#include <catch2/catch_test_macros.hpp>

#include <set>

using ace::game::AttractMode;
using ace::game::CourseNumber;
using ace::game::CourseSet;
using ace::game::Random;

TEST_CASE("the attract mode moves on by 1 to 4 courses and 1 to 3 machines") {
  Random random(3);
  AttractMode attract;
  const CourseSet replays = CourseSet{}.set();
  AttractMode::Turn last = attract.Next(random, replays);
  CHECK(last.course == CourseNumber{});
  CHECK(last.machine == 0);
  CHECK(!last.isReplay);
  std::set<int> courseSteps;
  std::set<int> machineSteps;
  for (int i = 1; i < 500; ++i) {
    const AttractMode::Turn turn = attract.Next(random, replays);
    // Every other turn is a replay.
    CHECK(turn.isReplay == (i % 2 == 1));
    courseSteps.insert((turn.course.Index() - last.course.Index() + 36) % 36);
    machineSteps.insert((turn.machine - last.machine + 8) % 8);
    last = turn;
  }
  CHECK(courseSteps == std::set{1, 2, 3, 4});
  CHECK(machineSteps == std::set{1, 2, 3});
}

TEST_CASE("a course without a replay gets the course demo") {
  Random random(3);
  AttractMode attract;
  for (int i = 0; i < 10; ++i) {
    CHECK(!attract.Next(random, {}).isReplay);
  }
}
