#include "GamePlayer.hpp"
#include "MadeCourse.hpp"
#include "PlayerCourses.hpp"
#include "game/Road.hpp"
#include "game/Ticks.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <set>
#include <vector>

using ace::game::Control;
using ace::game::ControlSet;
using ace::game::Course;
using ace::game::CourseNumber;
using ace::game::PlaceOnRoad;
using ace::game::ROAD_MIDDLE;
using ace::game::RoadKind;
using ace::game::TICK_LENGTH;
using ace::game::TrackZone;
using ace::game::ZoneKind;
using ace::tests::Play;
using ace::tests::Script;
using std::chrono::nanoseconds;

namespace {

  // A straight between high walls with a ramp and a boost pad, all across
  // the road. A stage's first two also have a jump, which can end beside the
  // road.
  Course Straight(const CourseNumber& number) {
    Course course = ace::tests::StraightCourse(RoadKind::HIGH_WALLS, 4000.0f);
    const auto add = [&course](ZoneKind kind, int segment) -> TrackZone& {
      TrackZone& zone = course.zones.emplace_back();
      zone.kind = kind;
      zone.segment = segment;
      zone.begin = 0.3f;
      zone.end = 0.34f;
      zone.right = 1.0f;
      return zone;
    };
    if (number.course < 2) {
      add(ZoneKind::JUMP, 0);
    }
    add(ZoneKind::RAMP, 1).flight = {
        .ticks = 30.0f,
        .control = PlaceOnRoad(1.6f, ROAD_MIDDLE, 100.0f),
        .landing = PlaceOnRoad(1.9f, ROAD_MIDDLE, 30.0f),
    };
    add(ZoneKind::BOOST, 2);
    return course;
  }

  // Drives on it from side to side, so that the car scrapes along a wall.
  void Zigzag(Script& script, int rounds) {
    for (int i = 0; i < rounds; ++i) {
      script.Hold({Control::BUTTON, Control::RIGHT}, 4);
      script.Hold({Control::BUTTON, Control::LEFT}, 8);
      script.Hold({Control::BUTTON, Control::RIGHT}, 4);
    }
  }

  // From the opening to a practice race, with every view.
  Script ToPractice(int courseSteps) {
    Script script;
    script.Wait(70).Press(Control::BUTTON).Wait(260);
    script.Press(Control::BUTTON).Press(Control::DOWN);
    for (int i = 0; i < courseSteps; ++i) {
      script.Press(Control::RIGHT);
    }
    script.Press(Control::BUTTON).Wait(70);
    script.Press(Control::VIEW_1).Wait(10);
    script.Press(Control::VIEW_3).Wait(10);
    script.Press(Control::VIEW_4).Wait(10);
    script.Press(Control::VIEW_2);
    return script;
  }

  // Every screen: a practice race that is finished, then the menu left
  // alone for a course demo and a replay, then a whole stage, in which the
  // car falls off the second course twice.
  Script EveryScreen() {
    Script script = ToPractice(0);
    Zigzag(script, 15);
    script.Wait(370 + 2070).Wait(370 + 500).Press(Control::BACK);
    script.Wait(40).Press(Control::BUTTON).Press(Control::UP);
    script.Press(Control::UP).Press(Control::BUTTON).Wait(65);
    Zigzag(script, 170);
    return script.Wait(1700);
  }

}  // namespace

// Recorded from our own game. It changes whenever the game's logic does, and
// is then recorded again; on one version of the code, every platform and
// every build must give this number.
TEST_CASE("a played game goes the same way on every platform") {
  const ace::tests::Played played = Play(EveryScreen(), Straight, TICK_LENGTH);
  CHECK(played.fingerprint == 0x90BACCF91D496D97U);
  // All but the way out.
  CHECK(played.screens == std::set<std::size_t>{0, 1, 2, 3, 4});
  CHECK(played.zones ==
        std::set{ZoneKind::BOOST, ZoneKind::JUMP, ZoneKind::RAMP});
  CHECK(played.falls == 2);
}

TEST_CASE("a played game goes the same way at every frame rate") {
  const auto playAt = [](nanoseconds frame) {
    return Play(EveryScreen(), Straight, frame).fingerprint;
  };
  const std::uint64_t one = playAt(TICK_LENGTH);
  CHECK(playAt(5 * TICK_LENGTH) == one);
  constexpr nanoseconds SECOND = std::chrono::seconds{1};
  CHECK(playAt(SECOND / 30) == one);
  CHECK(playAt(SECOND / 60) == one);
  CHECK(playAt(SECOND / 120) == one);
}

TEST_CASE("another input or another seed gives another fingerprint") {
  const Script script = EveryScreen();
  const std::uint64_t one = Play(script, Straight, TICK_LENGTH).fingerprint;
  CHECK(Play(script, Straight, TICK_LENGTH, 2).fingerprint != one);
  // One tick of steering the other way, in the race.
  constexpr std::size_t CHANGED = 500;
  CHECK(script.Ticks().at(CHANGED) ==
        ControlSet{Control::BUTTON, Control::LEFT});
  Script changed;
  for (std::size_t i = 0; i < script.Ticks().size(); ++i) {
    changed.Hold(i == CHANGED ? ControlSet{Control::BUTTON, Control::RIGHT}
                              : script.Ticks().at(i),
                 1);
  }
  CHECK(Play(changed, Straight, TICK_LENGTH).fingerprint != one);
}

// The next two are for scripts/compare-builds.sh, which compares what two
// builds print.
TEST_CASE("print the fingerprint of every screen", "[.fingerprints]") {
  std::cout << "every screen, on a made-up course: " << std::hex
            << Play(EveryScreen(), Straight, TICK_LENGTH).fingerprint << '\n';
}

TEST_CASE("print the fingerprints of the real courses", "[.fingerprints]") {
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  for (int i = 0; i < ace::game::COURSES; ++i) {
    // Most courses soon throw a car off that is driven like this.
    Script script = ToPractice(i);
    script.DriveAround(2000);
    const auto bring = [&](const CourseNumber& number) {
      return courses.at(static_cast<std::size_t>(number.Index()));
    };
    const CourseNumber number = CourseNumber::At(i);
    std::cout << "course " << number.stage + 1 << '-' << number.course + 1
              << ": " << std::hex
              << Play(script, bring, TICK_LENGTH).fingerprint << std::dec
              << '\n';
  }
}
