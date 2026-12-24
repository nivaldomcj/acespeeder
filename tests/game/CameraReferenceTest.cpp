// The cameras next to the original's own, from its code in an emulator
// (analysis/phase2/tracer/camera.py writes the files and says how). They
// decide nothing in a race, so being very close is enough.
#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "assets/player/ReplayFile.hpp"
#include "assets/player/ReplayFolders.hpp"
#include "game/OriginalCars.hpp"
#include "game/camera/RaceCameras.hpp"
#include "game/camera/ReplayCamera.hpp"
#include "game/screens/RaceScreen.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <string>
#include <vector>

using ace::game::CarState;
using ace::game::Control;
using ace::game::Controls;
using ace::game::ControlSet;
using ace::game::Course;
using ace::game::CourseNumber;
using ace::game::RaceMode;
using ace::game::RaceScreen;
using ace::game::Random;
using ace::game::Replay;
using ace::game::ReplayCamera;
using ace::math::Pose;
using ace::tests::OriginalFile;

namespace {

  // How far apart two cameras are, and how differently they look.
  struct Apart {
    float place = 0.0f;
    float look = 0.0f;

    void Take(const Pose& ours, const Pose& theirs) {
      place = std::max(place, Length(ours.position - theirs.position));
      const auto& a = ours.orientation;
      const auto& b = theirs.orientation;
      look = std::max({
          look,
          Length(a.right - b.right),
          Length(a.up - b.up),
          Length(a.forward - b.forward),
      });
    }
  };

  // Units of the world, and of a direction one unit long.
  constexpr float NEAR_PLACE = 0.05f;
  constexpr float NEAR_LOOK = 0.0005f;

  std::vector<Replay> ShippedReplays() {
    std::vector<Replay> replays;
    const auto files = ace::tests::GameFiles(".dat");
    for (int i = 0; i < ace::game::COURSES; ++i) {
      const std::string name =
          ace::assets::ReplayFolders::NameOf(CourseNumber::At(i));
      const auto& bytes = files.at(name);
      replays.push_back(ace::assets::ReadReplay(
          std::string(bytes.begin(), bytes.end()), name));
    }
    return replays;
  }

  ControlSet Held(const ace::game::CarInput& input) {
    ControlSet held;
    if (input.button) {
      held.Add(Control::BUTTON);
    }
    if (input.left) {
      held.Add(Control::LEFT);
    }
    if (input.right) {
      held.Add(Control::RIGHT);
    }
    return held;
  }

  constexpr std::array VIEWS{
      Control::VIEW_1,
      Control::VIEW_2,
      Control::VIEW_3,
      Control::VIEW_4,
  };

}  // namespace

TEST_CASE("the player's camera goes as the original's through whole races") {
  // With every view picked now and then, as camera.py presses them: from the
  // fly-by to the results.
  constexpr int EVERY = 300;
  constexpr int PRESSED = 150;
  constexpr int IN_FLY_BY = 100;
  OriginalFile file("camera.bin");
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  const std::vector<Replay> replays = ShippedReplays();
  int races = 0;
  for (; !file.IsAtEnd(); ++races) {
    const int index = file.Int();
    const int machine = file.Int();
    const int flyBy = file.Int();
    const int raceTicks = file.Int();
    const int results = file.Int();
    const Course& course = courses.at(static_cast<std::size_t>(index));
    const Replay& replay = replays.at(static_cast<std::size_t>(index));
    RaceScreen race(course,
                    {
                        .mode = RaceMode::PRACTICE,
                        .course = CourseNumber::At(index),
                        .machine = machine,
                    },
                    1);
    Controls controls;
    INFO("course " << index);
    Apart inFlyBy;
    for (int tick = 0; tick < flyBy; ++tick) {
      const bool isPressed = tick == IN_FLY_BY && index % 2 == 1;
      controls.Advance(isPressed ? ControlSet{Control::VIEW_4} : ControlSet{});
      static_cast<void>(race.Advance(course, controls));
      inFlyBy.Take(race.Camera().Now(), file.ReadPose());
    }
    CHECK(inFlyBy.place < NEAR_PLACE);
    CHECK(inFlyBy.look < NEAR_LOOK);
    Apart driven;
    for (int tick = 0; tick < raceTicks; ++tick) {
      ControlSet held = Held(replay.ticks.at(static_cast<std::size_t>(tick)));
      if (tick % EVERY == PRESSED) {
        held.Add(VIEWS.at(static_cast<std::size_t>(tick / EVERY) % 4));
      }
      controls.Advance(held);
      static_cast<void>(race.Advance(course, controls));
      driven.Take(race.Camera().Now(), file.ReadPose());
    }
    CHECK(driven.place < NEAR_PLACE);
    CHECK(driven.look < NEAR_LOOK);
    REQUIRE(race.CurrentPhase() == RaceScreen::Phase::RESULTS);
    Apart atTheEnd;
    for (int tick = 0; tick < results; ++tick) {
      controls.Advance({});
      static_cast<void>(race.Advance(course, controls));
      atTheEnd.Take(race.Camera().Now(), file.ReadPose());
    }
    CHECK(atTheEnd.place < NEAR_PLACE);
    CHECK(atTheEnd.look < NEAR_LOOK);
  }
  CHECK(races == ace::game::COURSES);
}

TEST_CASE("a replay's shots are the original's, for the same random numbers") {
  OriginalFile file("shots.bin");
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  const std::vector<Replay> replays = ShippedReplays();
  int races = 0;
  int slips = 0;
  int low = 0;
  std::array<int, ReplayCamera::SHOTS> seen{};
  for (; !file.IsAtEnd(); ++races) {
    const int index = file.Int();
    const int seed = file.Int();
    const int flyBy = file.Int();
    const int raceTicks = file.Int();
    const Course& course = courses.at(static_cast<std::size_t>(index));
    const Replay& replay = replays.at(static_cast<std::size_t>(index));
    RaceScreen race(course, {.machine = replay.machine}, 1);
    Controls controls;
    for (int tick = 0; tick < flyBy; ++tick) {
      controls.Advance({});
      static_cast<void>(race.Advance(course, controls));
    }
    ReplayCamera camera{Random(static_cast<std::uint64_t>(seed))};
    camera.Start(course, race.PlayersCar().State());
    INFO("course " << index);
    Apart apart;
    int otherShots = 0;
    for (int tick = 0; tick < raceTicks; ++tick) {
      controls.Advance(Held(replay.ticks.at(static_cast<std::size_t>(tick))));
      static_cast<void>(race.Advance(course, controls));
      camera.Advance(course, race.PlayersCar().State());
      const int shot = file.Int();
      const bool isSlip = file.Int() != 0;
      const Pose theirs = file.ReadPose();
      otherShots += static_cast<int>(camera.CurrentShot()) == shot ? 0 : 1;
      ++seen.at(static_cast<std::size_t>(shot));
      // Where the original leaves the course's own points, we don't.
      if (isSlip) {
        ++slips;
      } else if (theirs.position.y < ReplayCamera::LOWEST) {
        // Nor do we go below the ground with it: only above that place.
        ++low;
        Pose above = theirs;
        above.position.y = ReplayCamera::LOWEST;
        above.orientation = camera.Place().orientation;
        apart.Take(camera.Place(), above);
      } else {
        apart.Take(camera.Place(), theirs);
      }
    }
    CHECK(otherShots == 0);
    // Some of them come so close to the car that a twentieth of a unit turns
    // them by a tenth of a degree.
    CHECK(apart.place < 2.0f * NEAR_PLACE);
    CHECK(apart.look < 10.0f * NEAR_LOOK);
  }
  CHECK(races == ace::game::COURSES);
  CHECK(std::ranges::min(seen) > 1000);
  // Few enough to leave out.
  CHECK(slips < 2000);
  CHECK(low > 0);
  CHECK(low < 500);
}

TEST_CASE("the cameras of the endings are the original's") {
  OriginalFile file("endings.bin");
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  int count = 0;
  for (; !file.IsAtEnd(); ++count) {
    const int which = file.Int();
    const Course& course = courses.at(static_cast<std::size_t>(file.Int()));
    const int ticks = file.Int();
    Pose before = file.ReadPose();
    INFO("camera " << which);
    Apart apart;
    for (int tick = 0; tick < ticks; ++tick) {
      const Pose car = file.ReadPose();
      const Pose theirs = file.ReadPose();
      switch (which) {
        case 0:
          before.orientation = ace::math::Facing(before.position, car.position);
          break;
        case 1:
          before = ace::game::FallCamera(car, tick);
          break;
        case 2:
          before = ace::game::TimeOutCamera(car, tick);
          break;
        case 3:
          before = ace::game::PowerDownCamera(car, tick);
          break;
        default:
          before = ace::game::GameOverCamera(course, before.position, tick);
          break;
      }
      apart.Take(before, theirs);
    }
    CHECK(apart.place < NEAR_PLACE);
    CHECK(apart.look < NEAR_LOOK);
  }
  CHECK(count == 30);
}

TEST_CASE("each segment reaches as far as in the running game") {
  // From the dumps of its courses, which begin at 0x44f510: the table at
  // 0x450c50.
  constexpr std::size_t FROM = 0x1740;
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  float worst = 0.0f;
  for (int i = 0; i < ace::game::COURSES; ++i) {
    const CourseNumber number = CourseNumber::At(i);
    const auto dump = ace::tests::LocalFile(
        std::format("analysis/phase2/courses/course_{}_{}.bin",
                    number.stage + 1, number.course + 1));
    const Course& course = courses.at(static_cast<std::size_t>(i));
    for (std::size_t segment = 0; segment + 1 < course.segments.size();
         ++segment) {
      float theirs = 0.0f;
      std::memcpy(&theirs, &dump.at(FROM + segment * sizeof(theirs)),
                  sizeof(theirs));
      const float ours = ReachOf(course, static_cast<int>(segment)).radius;
      worst = std::max(worst, std::abs(ours - theirs));
    }
  }
  CHECK(worst < 0.01f);
}
