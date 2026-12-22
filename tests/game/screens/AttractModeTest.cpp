#include "game/screens/AttractMode.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <set>

using ace::game::AttractMode;
using ace::game::CourseNumber;
using ace::game::CourseSet;
using ace::game::Random;
using ace::game::SaveData;
using ace::game::STAGES;

TEST_CASE("the attract mode moves on by 1 to 4 courses and 1 to 3 machines") {
  Random random(3);
  AttractMode attract;
  SaveData save;
  const CourseSet replays = CourseSet{}.set();
  AttractMode::Turn last = attract.Next(random, replays, save, STAGES);
  CHECK(last.course == CourseNumber{});
  CHECK(last.machine == 0);
  CHECK(!last.isReplay);
  std::set<int> courseSteps;
  std::set<int> machineSteps;
  for (int i = 1; i < 500; ++i) {
    const AttractMode::Turn turn = attract.Next(random, replays, save, STAGES);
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
  SaveData save;
  for (int i = 0; i < 10; ++i) {
    CHECK(!attract.Next(random, {}, save, STAGES).isReplay);
  }
}

TEST_CASE("the attract mode goes on where the save says") {
  Random random(3);
  AttractMode attract;
  SaveData save{.attractCourse = 20, .attractMachine = 6};
  const AttractMode::Turn turn = attract.Next(random, {}, save, STAGES);
  CHECK(turn.course == CourseNumber::At(20));
  CHECK(turn.machine == 6);
  // The save has the next one.
  CHECK(save.attractCourse > 20);
  CHECK(save.attractCourse <= 24);
  CHECK(save.attractMachine != 6);
}

TEST_CASE("with the remix, one turn in four is on one of its courses") {
  Random random(3);
  AttractMode attract;
  SaveData save;
  const CourseSet replays = CourseSet{}.set();
  constexpr int TURNS = 4000;
  int remixTurns = 0;
  // Each game's courses go on from where they were, whatever comes between.
  std::array<int, 2> next{0, 0};
  std::array<std::set<int>, 2> steps;
  std::set<int> remixCourses;
  for (int i = 0; i < TURNS; ++i) {
    const AttractMode::Turn turn =
        attract.Next(random, replays, save, ace::game::ALL_STAGES);
    CHECK(turn.isReplay == (i % 2 == 1));
    const bool isRemix = ace::game::IsRemix(turn.course.stage);
    // The remix's count without gaps, four to a stage.
    const int place = isRemix ? (turn.course.stage - 6) * 4 + turn.course.course
                              : turn.course.Index();
    const std::size_t game = isRemix ? 1 : 0;
    const int count = isRemix ? 12 : 36;
    CHECK(place == next.at(game));
    next.at(game) = isRemix ? save.attractRemixCourse : save.attractCourse;
    steps.at(game).insert((next.at(game) - place + count) % count);
    if (isRemix) {
      ++remixTurns;
      remixCourses.insert(place);
      CHECK(turn.course.course < 4);
    }
  }
  CHECK(steps.at(0) == std::set{1, 2, 3, 4});
  CHECK(steps.at(1) == std::set{1, 2, 3});
  CHECK(remixCourses.size() == 12);
  CHECK(remixTurns > TURNS / 5);
  CHECK(remixTurns < TURNS * 3 / 10);
}

TEST_CASE("without the remix the attract mode never comes to its courses") {
  Random random(3);
  AttractMode attract;
  SaveData save{.attractRemixCourse = 5};
  for (int i = 0; i < 500; ++i) {
    CHECK(attract.Next(random, {}, save, STAGES).course.stage < STAGES);
  }
  CHECK(save.attractRemixCourse == 5);
}
