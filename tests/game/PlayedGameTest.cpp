#include "GamePlayer.hpp"
#include "MadeCourse.hpp"
#include "PlayerCourses.hpp"
#include "game/Ticks.hpp"

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <set>
#include <vector>

using ace::game::Control;
using ace::game::Course;
using ace::game::CourseNumber;
using ace::game::TICK_LENGTH;
using ace::tests::Play;
using ace::tests::Script;
using std::chrono::nanoseconds;

namespace {

  Course Ring(const CourseNumber& /*number*/) {
    return ace::tests::RingCourse();
  }

  // From the opening to a practice race, with every view.
  Script ToPractice(int courseSteps) {
    Script script;
    script.Wait(70).Press(Control::BUTTON).Wait(260);
    script.Press(Control::BUTTON).Press(Control::DOWN);
    for (int i = 0; i < courseSteps; ++i) {
      script.Press(Control::RIGHT);
    }
    script.Press(Control::BUTTON).Wait(100);
    script.Press(Control::VIEW_1).Wait(100);
    script.Press(Control::VIEW_3).Wait(100);
    script.Press(Control::VIEW_4).Wait(100);
    script.Press(Control::VIEW_2);
    return script;
  }

  // Every screen: a practice race that is finished, then the menu left
  // alone for a course demo and a replay, then a whole stage.
  Script EveryScreen() {
    Script script = ToPractice(0);
    script.Wait(200).Press(Control::BUTTON);
    script.Wait(370 + 2070).Wait(370 + 500).Press(Control::BACK);
    script.Wait(40).Press(Control::BUTTON).Press(Control::UP);
    script.Press(Control::UP).Press(Control::BUTTON).Wait(65);
    for (int i = 0; i < 6; ++i) {
      script.Wait(50).Press(Control::BUTTON);
    }
    return script.Wait(1700);
  }

}  // namespace

// Recorded from our own game. It changes whenever the game's logic does, and
// is then recorded again; on one version of the code, every platform and
// every build must give this number.
TEST_CASE("a played game goes the same way on every platform") {
  const ace::tests::Played played = Play(EveryScreen(), Ring, TICK_LENGTH);
  CHECK(played.fingerprint == 0xF8DF911EAE970620U);
  // All but the way out.
  CHECK(played.screens == std::set<std::size_t>{0, 1, 2, 3, 4});
}

TEST_CASE("a played game goes the same way at every frame rate") {
  const auto playAt = [](nanoseconds frame) {
    return Play(EveryScreen(), Ring, frame).fingerprint;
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
  const std::uint64_t one = Play(script, Ring, TICK_LENGTH).fingerprint;
  CHECK(Play(script, Ring, TICK_LENGTH, 2).fingerprint != one);
  // One tick of steering, which nothing follows yet, in the race.
  Script changed;
  for (std::size_t i = 0; i < script.Ticks().size(); ++i) {
    changed.Hold(
        i == 500 ? ace::game::ControlSet{Control::LEFT} : script.Ticks().at(i),
        1);
  }
  CHECK(Play(changed, Ring, TICK_LENGTH).fingerprint != one);
}

// The next two are for scripts/compare-builds.sh, which compares what two
// builds print.
TEST_CASE("print the fingerprint of every screen", "[.fingerprints]") {
  std::cout << "every screen, on a made-up course: " << std::hex
            << Play(EveryScreen(), Ring, TICK_LENGTH).fingerprint << '\n';
}

TEST_CASE("print the fingerprints of the real courses", "[.fingerprints]") {
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  for (int i = 0; i < ace::game::COURSES; ++i) {
    Script script = ToPractice(i);
    script.Wait(2000);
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
