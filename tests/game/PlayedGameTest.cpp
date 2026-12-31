#include "PlayerCourses.hpp"
#include "game/GamePlayer.hpp"
#include "game/MadeCourse.hpp"
#include "game/base/Ticks.hpp"
#include "game/course/Road.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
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
using ace::game::RaceMode;
using ace::game::RaceSetup;
using ace::game::ROAD_MIDDLE;
using ace::game::RoadKind;
using ace::game::TICK_LENGTH;
using ace::game::TrackZone;
using ace::game::ZoneKind;
using ace::tests::AllOpen;
using ace::tests::Pick;
using ace::tests::Play;
using ace::tests::Script;
using ace::tests::ThroughMenu;
using std::chrono::nanoseconds;
using Choice = ace::game::MenuScreen::Choice;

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

  // How long the fly-by lasts on Straight.
  constexpr int FLY_BY = 51;

  // The first ticks of one race's controls, from the tick it starts.
  void Add(Script& script, const Script& race, int length) {
    for (int tick = 0; tick < length; ++tick) {
      script.Hold(race.Ticks().at(static_cast<std::size_t>(tick)), 1);
    }
  }

  // Presses the button now and then for so long: it moves the results and
  // a failure on, and does nothing in a fly-by.
  void PressOn(Script& race, int ticks) {
    constexpr int EVERY = 20;
    for (int tick = 0; tick < ticks; tick += EVERY) {
      race.Press(Control::BUTTON).Wait(EVERY - 2);
    }
  }

  // A race on Straight that lasts so long: the fly-by, then over the jump
  // and on to the finish, scraping along the walls, and through the
  // results.
  Script Finish() {
    Script race;
    race.Wait(FLY_BY - 3).Hold({Control::BUTTON}, 40);
    Zigzag(race, 6);
    race.Hold({Control::BUTTON}, 100);
    PressOn(race, 1500);
    return race;
  }

  // A race without a jump in which the car waits after the start until the
  // others come round and bump into it, then drives on among them.
  Script Lapped() {
    Script race;
    race.Wait(FLY_BY + 280).Hold({Control::BUTTON}, 300);
    PressOn(race, 1500);
    return race;
  }

  // The same, but into the jump at an angle, to land beside the road and
  // fall: the race is run again.
  Script FallOff() {
    Script race;
    race.Wait(FLY_BY).Hold({Control::BUTTON, Control::LEFT}, 12);
    race.Hold({Control::BUTTON}, 200);
    PressOn(race, 1500);
    return race;
  }

  // Through the menu, and until its doors are closed and the race begins.
  // last: the race picked before, on which the menu opens.
  // stages: how many there are to pick from.
  void Add(Script& script, const Pick& pick, const RaceSetup& last = {},
           int stages = ace::game::STAGES) {
    constexpr int DOORS = 60;
    script.Append(ThroughMenu(pick, last, {}, stages)).Wait(DOORS);
  }

  // What the menu opens on after the practice race, and after its replay.
  constexpr RaceSetup AFTER_PRACTICE{.mode = RaceMode::PRACTICE, .machine = 1};
  constexpr RaceSetup AFTER_REPLAY{.mode = RaceMode::REPLAY, .machine = 1};

  // From the opening to a practice race, with every view.
  Script ToPractice(const CourseNumber& course,
                    int stages = ace::game::STAGES) {
    Script script;
    script.Wait(90).Press(Control::BUTTON).Wait(210);
    Add(script, Pick{.mode = Choice::PRACTICE, .machine = 1, .course = course},
        {}, stages);
    script.Wait(10);
    script.Press(Control::VIEW_1).Wait(10);
    script.Press(Control::VIEW_3).Wait(10);
    script.Press(Control::VIEW_4).Wait(10);
    script.Press(Control::VIEW_2);
    return script;
  }

  // A practice race that is paused on the way, slowed down and finished,
  // through its results to the menu.
  Script Practice() {
    Script race;
    race.Hold({Control::BUTTON}, 40);
    race.Press(Control::BACK).Wait(20);
    race.Press(Control::RIGHT).Press(Control::LEFT).Press(Control::BACK);
    Zigzag(race, 6);
    // The brake, first against the button and then alone.
    race.Hold({Control::BUTTON, Control::BRAKE}, 5).Hold({Control::BRAKE}, 5);
    race.Hold({Control::BUTTON}, 100);
    PressOn(race, 1500);
    return race;
  }

  // From the menu to the replay of that race, which is paused on the way and
  // left alone.
  Script Watch() {
    Script script;
    Add(script, Pick{.mode = Choice::REPLAY}, AFTER_PRACTICE);
    script.Wait(80);
    script.Press(Control::BUTTON).Wait(10).Press(Control::BUTTON);
    return script.Wait(1000);
  }

  // A look at the settings, and out of them with other ones.
  Script Settings() {
    constexpr int PAGE = 45;
    constexpr int TURN = 11;
    Script script;
    script.Wait(55).Press(Control::BUTTON).Wait(PAGE);
    // The menu opens on the replay's mode.
    const auto from = ace::game::MenuScreen::ChoiceOf(AFTER_REPLAY.mode);
    for (int i = static_cast<int>(from); i < static_cast<int>(Choice::SETTINGS);
         ++i) {
      script.Press(Control::RIGHT).Wait(TURN);
    }
    script.Press(Control::BUTTON).Wait(PAGE);
    // Another quality, and then another texture by hand.
    script.Press(Control::BUTTON).Wait(TURN).Press(Control::RIGHT);
    script.Press(Control::DOWN).Press(Control::RIGHT);
    script.Press(Control::BACK).Wait(TURN);
    // Without sound effects.
    script.Press(Control::UP).Press(Control::UP).Press(Control::BUTTON);
    script.Wait(TURN).Press(Control::DOWN).Press(Control::LEFT);
    script.Press(Control::BACK).Wait(TURN).Press(Control::BACK).Wait(PAGE);
    return script.Press(Control::BACK).Wait(PAGE);
  }

  // Every screen: a practice race that is paused, finished and saved, its
  // replay, paused too, then the settings, the menu left alone for a course
  // demo and the same replay on another course, then a whole stage, in which
  // the car falls off the second course twice and is lapped on the third. Each
  // race's part is as long as the race was when it was recorded, so that the
  // next one starts with its race.
  Script EveryScreen() {
    Script script = ToPractice({});
    Add(script, Practice(), 477);
    Add(script, Watch(), 1061);
    script.Append(Settings());
    script.Wait(3520);
    // Each machine jumps in a way of its own, and this one falls.
    Add(script, Pick{.mode = Choice::RACING, .machine = 2}, AFTER_REPLAY);
    Add(script, Finish(), 507);
    Add(script, FallOff(), 375);
    Add(script, FallOff(), 375);
    Add(script, Finish(), 507);
    Add(script, Lapped(), 754);
    Add(script, Finish(), 487);
    Add(script, Finish(), 487);
    // With the stage's Congratulation.
    Add(script, Finish(), 801);
    // The rank, and the menu after it.
    return script.Wait(400);
  }

  // Plays each course of some stages, counted from 0, and prints its
  // fingerprint. courses: each at its number's index; the opening shows one
  // of its own first.
  void PrintAll(const std::vector<Course>& courses, int from, int to) {
    const auto bring = [&courses](const CourseNumber& number) {
      return courses.at(static_cast<std::size_t>(number.Index()));
    };
    for (int stage = from; stage < to; ++stage) {
      for (int course = 0; course < ace::game::CoursesIn(stage); ++course) {
        // Most courses soon throw a car off that is driven like this.
        Script script = ToPractice({.stage = stage, .course = course}, to);
        script.DriveAround(2000);
        std::cout
            << "course " << stage + 1 << '-' << course + 1 << ": " << std::hex
            << Play(script, bring, TICK_LENGTH, 1, AllOpen(), to).fingerprint
            << std::dec << '\n';
      }
    }
  }

}  // namespace

// Recorded from our own game. It changes whenever the game's logic does, and
// is then recorded again; on one version of the code, every platform and
// every build must give this number.
TEST_CASE("a played game goes the same way on every platform") {
  const ace::tests::Played played = Play(EveryScreen(), Straight, TICK_LENGTH);
  CHECK(played.fingerprint == 0xEE2535F2AAF7AC62U);
  // All but the way out.
  CHECK(played.screens == std::set<std::size_t>{0, 1, 2, 3, 4});
  CHECK(played.zones ==
        std::set{ZoneKind::BOOST, ZoneKind::JUMP, ZoneKind::RAMP});
  CHECK(played.falls == 2);
  CHECK(played.bumps > 20);
  using Phase = ace::game::RaceScreen::Phase;
  CHECK(played.phases == std::set{Phase::FLY_BY, Phase::RACE, Phase::PAUSE,
                                  Phase::RESULTS, Phase::CLOSING,
                                  Phase::FAILURE});
  CHECK(played.finishes == 9);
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
  // One tick of steering the other way, in the practice race.
  const ControlSet left{Control::BUTTON, Control::LEFT};
  const std::size_t changed = static_cast<std::size_t>(
      std::ranges::find(script.Ticks(), left) - script.Ticks().begin());
  REQUIRE(changed < 1000);
  Script other;
  for (std::size_t i = 0; i < script.Ticks().size(); ++i) {
    other.Hold(i == changed ? ControlSet{Control::BUTTON, Control::RIGHT}
                            : script.Ticks().at(i),
               1);
  }
  CHECK(Play(other, Straight, TICK_LENGTH).fingerprint != one);
}

// The next three are for scripts/dev/compare-builds.sh, which compares what two
// builds print.
TEST_CASE("print the fingerprint of every screen", "[.fingerprints]") {
  std::cout << "every screen, on a made-up course: " << std::hex
            << Play(EveryScreen(), Straight, TICK_LENGTH).fingerprint << '\n';
}

TEST_CASE("print the fingerprints of the real courses", "[.fingerprints]") {
  PrintAll(ace::tests::PlayerCourses(), 0, ace::game::STAGES);
}

TEST_CASE("print the fingerprints of the remix's courses", "[.fingerprints]") {
  PrintAll(ace::tests::AllCourses(), ace::game::STAGES, ace::game::ALL_STAGES);
}
