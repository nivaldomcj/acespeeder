#include "game/Game.hpp"
#include "game/GamePlayer.hpp"
#include "game/MadeCourse.hpp"
#include "game/MadeRace.hpp"
#include "game/race/Sounds.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>
#include <optional>
#include <set>
#include <variant>

using ace::game::Control;
using ace::game::ControlSet;
using ace::game::Course;
using ace::game::Game;
using ace::game::MenuScreen;
using ace::game::OpeningScreen;
using ace::game::RaceScreen;
using ace::game::SaveData;
using ace::game::Sound;
using ace::game::TickSounds;
using ace::game::Tune;
using ace::tests::Race;
using ace::tests::Script;
using ace::tests::ThroughMenu;
using Choice = ace::game::MenuScreen::Choice;
using Phase = ace::game::RaceScreen::Phase;

namespace {

  Course LongStraight() {
    Course course = ace::tests::StraightCourse();
    course.laps = 100;
    return course;
  }

  // Ticks until a sound starts, at most so many; returns how many it took.
  int Until(Race& race, Sound sound, int most, const ControlSet& held = {}) {
    int ticks = 0;
    bool isHeard = false;
    while (!isHeard && ticks < most) {
      race.Tick(held);
      isHeard = race.Screen().Sounds().Starts(sound);
      ++ticks;
    }
    return ticks;
  }

  // Plays a script on made-up straights with pads, whose music setting is 3.
  class Listener {
  public:
    explicit Listener(const SaveData& save = {}) : game(1, {}, save) {}

    void Play(const Script& script) {
      for (const ControlSet& held : script.Ticks()) {
        Tick(held);
      }
    }

    void Tick(const ControlSet& held = {}) {
      constexpr int MUSIC = 3;
      game.Advance(held);
      if (game.NeededCourse()) {
        wasSilentAtLoad = !game.Music().has_value();
        Course course = ace::tests::StraightCourse();
        course.music = MUSIC;
        for (int segment = 0; segment < 4; ++segment) {
          course.zones.push_back({
              .segment = segment,
              .begin = 0.4f,
              .end = 0.5f,
              .left = 0.0f,
              .right = 1.0f,
          });
        }
        game.GiveCourse(course);
      }
      if (const auto tune = game.Music()) {
        tunes.insert(tune->start);
      }
    }

    template <typename Screen>
    void WaitFor() {
      for (int i = 0; !std::holds_alternative<Screen>(game.CurrentScreen());
           ++i) {
        REQUIRE(i < 5000);
        Tick();
      }
    }

    [[nodiscard]] const Game& Played() const {
      return game;
    }
    // -1 for none.
    [[nodiscard]] int Number() const {
      return game.Music() ? game.Music()->number : -1;
    }
    [[nodiscard]] bool WasSilentAtLoad() const {
      return wasSilentAtLoad;
    }
    [[nodiscard]] std::size_t TunesHeard() const {
      return tunes.size();
    }

  private:
    Game game;
    std::set<int> tunes;
    bool wasSilentAtLoad = false;
  };

}  // namespace

TEST_CASE("the engine runs from the line on, and not in a pause") {
  Race race(ace::tests::RingCourse());
  while (race.Screen().IsFlyingBy()) {
    CHECK(!race.Screen().Sounds().Engine().has_value());
    race.Tick();
  }
  const auto engine = [&race] {
    return race.Screen().Sounds().Engine().value_or(ace::game::EngineSound{});
  };
  const int start = engine().rate;
  CHECK(start > 50'000);
  // It falls when the button is let go of, down to its rest.
  race.Hold({}, 10);
  CHECK(engine().rate < start);
  race.Hold({}, 30);
  CHECK(engine().rate == 3000);
  // Steering right moves it to the left.
  race.Tick({Control::BUTTON, Control::RIGHT});
  CHECK(engine().rate > 3000);
  CHECK(engine().pan < 0);

  race.Tick({Control::BACK});
  CHECK(race.Screen().CurrentPhase() == Phase::PAUSE);
  CHECK(race.Screen().Sounds().Starts(Sound::CONFIRM));
  CHECK(!race.Screen().Sounds().Engine().has_value());
  race.Tick();
  CHECK(race.Screen().Sounds() == TickSounds{});
  race.Tick({Control::RIGHT});
  CHECK(race.Screen().Sounds().Starts(Sound::CURSOR));
  race.Tick({Control::LEFT});
  CHECK(race.Screen().Sounds().Starts(Sound::CURSOR));
  race.Tick({Control::BUTTON});
  CHECK(race.Screen().CurrentPhase() == Phase::RACE);
  CHECK(race.Screen().Sounds().Starts(Sound::CONFIRM));
  CHECK(race.Screen().Sounds().Engine().has_value());
}

TEST_CASE("the last 16 seconds beep once each") {
  Course course = LongStraight();
  // A limit of 18 seconds.
  course.baseTime = 12.0;
  Race race(course);
  race.FlyBy();
  ace::tests::SideLane lane;
  int beeps = 0;
  int last = 0;
  int tick = 0;
  for (; race.Screen().CurrentPhase() == Phase::RACE; ++tick) {
    REQUIRE(tick < 2000);
    // Standing still, out of the others' way.
    race.Tick(lane.Next(race.Screen().PlayersCar().State(), false));
    if (race.Screen().Sounds().Starts(Sound::TIME_WARNING)) {
      // A second is 30 ticks and a bit.
      CHECK((beeps == 0 || std::abs(tick - last - 30) <= 1));
      last = tick;
      ++beeps;
    }
  }
  CHECK(beeps == 16);
  CHECK(race.Screen().FailureOf() == RaceScreen::Failure::TIME_OUT);
  // It ends without a sound.
  CHECK(race.Screen().Sounds() == TickSounds{});
}

TEST_CASE("little power warns until the race is over, then it explodes") {
  Race race(LongStraight(), {.power = 10.5f});
  race.FlyBy();
  CHECK(!race.Screen().Sounds().WarnsOfPower());
  bool isWarning = false;
  for (int tick = 0; race.Screen().CurrentPhase() == Phase::RACE; ++tick) {
    REQUIRE(tick < 5000);
    // It never stops in between.
    CHECK((!isWarning || race.Screen().Sounds().WarnsOfPower()));
    isWarning = race.Screen().Sounds().WarnsOfPower();
    race.Tick({Control::BUTTON, Control::LEFT});
  }
  CHECK(isWarning);
  REQUIRE(race.Screen().FailureOf() == RaceScreen::Failure::POWER_DOWN);
  const TickSounds& end = race.Screen().Sounds();
  CHECK(end.Starts(Sound::EXPLOSION));
  CHECK(!end.WarnsOfPower());
  CHECK(!end.Engine().has_value());
}

TEST_CASE("a car that falls off explodes as it reaches the ground") {
  Course course = ace::tests::StraightCourse();
  ace::tests::SetKind(course.segments.front(), ace::game::RoadKind::GAP);
  Race race(course);
  race.FlyBy();
  race.Through(Phase::RACE);
  REQUIRE(race.Screen().FailureOf() == RaceScreen::Failure::FELL_OFF);
  CHECK(!race.Screen().Sounds().Starts(Sound::EXPLOSION));
  CHECK(Until(race, Sound::EXPLOSION, 1000) < 1000);
  CHECK(race.Screen().PlayersCar().State().pose.position.y == 0.0f);
  CHECK(Until(race, Sound::EXPLOSION, 50) == 50);
}

TEST_CASE("a bump's crash sounds on the side of the other machine") {
  using ace::game::PanTowards;
  // Turned a quarter to the right: what lies towards z is to its left.
  const ace::math::Orientation turned = ace::math::AroundY(1.5707964f);
  CHECK(PanTowards({.x = 1.0f}, {}) > 3000);
  CHECK(PanTowards({.x = -7.0f}, {}) < -3000);
  CHECK(std::abs(PanTowards({.z = 1.0f}, {})) < 10);
  CHECK(PanTowards({.z = 1.0f}, turned) < -3000);
  CHECK(PanTowards({.y = 1.0f}, {}) == 0);
}

TEST_CASE("a wall's crash sounds from where its sparks start") {
  const Course course = ace::tests::RingCourse();
  Race race(course);
  race.FlyBy();
  // Into the left wall. The same tick, run on a copy of the car, says where
  // the sparks start: steering into it, that is even on the right, as in the
  // original (WallsTest).
  ace::game::CarEvents hit;
  for (int tick = 0; !race.Screen().Sounds().Starts(Sound::CRASH); ++tick) {
    REQUIRE(tick < 400);
    ace::game::Car copy = race.Screen().PlayersCar();
    hit = copy.Advance(course, {.button = true, .left = true});
    race.Tick({Control::BUTTON, Control::LEFT});
  }
  CHECK(hit.hit == ace::game::WallHit::LEFT);
  CHECK(race.Screen().Sounds().CrashPan() ==
        static_cast<int>(hit.sparksFrom.x * 450.0));
}

TEST_CASE("only the road's own walls and ceiling sound when they are hit") {
  using ace::game::CarEvents;
  using ace::game::WallHit;
  const auto after = [](WallHit hit, float side) {
    TickSounds sounds;
    sounds.Start(CarEvents{.hit = hit, .sparksFrom = {.x = side, .y = 10.0f}});
    return sounds;
  };
  CHECK(after(WallHit::LEFT, -7.0f).Starts(Sound::CRASH));
  // Panned from where the sparks start: 450 for each unit to the side, cut
  // towards the middle.
  CHECK(after(WallHit::LEFT, -6.999f).CrashPan() == -3149);
  CHECK(after(WallHit::RIGHT, 20.0f).CrashPan() == 9000);
  CHECK(after(WallHit::CEILING, 0.0f).Starts(Sound::CRASH));
  CHECK(after(WallHit::CEILING, 0.0f).CrashPan() == 0);
  // From outside there are only sparks.
  CHECK(after(WallHit::OUTSIDE, 0.0f) == TickSounds{});
  CHECK(after(WallHit::NONE, 0.0f) == TickSounds{});
}

TEST_CASE("the results' question clicks") {
  using Step = RaceScreen::ResultStep;
  Race race(ace::tests::StraightCourse());
  race.DriveToTheEnd();
  REQUIRE(race.Screen().CurrentPhase() == Phase::RESULTS);
  // The lap that ends the race.
  CHECK(race.Screen().Sounds().Starts(Sound::LAP));
  race.Through(Step::GOAL);
  while (race.Screen().CurrentResultStep() == Step::FIGURES) {
    race.Press(Control::BUTTON);
    CHECK(!race.Screen().Sounds().Starts(Sound::CONFIRM));
  }
  REQUIRE(race.Screen().CurrentResultStep() == Step::REPLAY_QUESTION);
  race.Tick({Control::RIGHT});
  CHECK(race.Screen().Sounds().Starts(Sound::CURSOR));
  race.Hold({}, 10);
  race.Tick({Control::BUTTON});
  CHECK(race.Screen().Sounds().Starts(Sound::CONFIRM));
}

TEST_CASE("every screen has its tune, which starts anew with it") {
  Listener listener(ace::tests::AllOpen());
  CHECK(listener.Number() == -1);
  listener.WaitFor<MenuScreen>();
  CHECK(listener.Number() == Tune::MENU);
  listener.Play(ThroughMenu({.mode = Choice::PRACTICE}));
  listener.WaitFor<RaceScreen>();
  CHECK(listener.Number() == Tune::FIRST_COURSE + 3);
  CHECK(listener.TunesHeard() == 2);
  // It was silent while the course was read.
  CHECK(listener.WasSilentAtLoad());
  // Out of the pause the same playing goes on; the menu's is a new one.
  while (std::get<RaceScreen>(listener.Played().CurrentScreen()).IsFlyingBy()) {
    listener.Tick();
  }
  listener.Play(Script().Press(Control::BACK).Press(Control::BACK));
  CHECK(listener.TunesHeard() == 2);
  listener.Play(Script()
                    .Press(Control::BACK)
                    .Press(Control::RIGHT)
                    .Press(Control::BUTTON));
  listener.WaitFor<MenuScreen>();
  CHECK(listener.Number() == Tune::MENU);
  CHECK(listener.TunesHeard() == 3);
}

TEST_CASE("the sound's settings are heard at once") {
  Listener listener;
  listener.WaitFor<MenuScreen>();
  listener.Play(ThroughMenu({.mode = Choice::SETTINGS}));
  const auto options = [&listener] {
    return listener.Played().Saved().options;
  };
  // The third row of the list, whose page starts with the music.
  listener.Play(Script()
                    .Press(Control::DOWN)
                    .Press(Control::DOWN)
                    .Press(Control::BUTTON)
                    .Wait(12));
  const auto turn = [&listener] {
    listener.Tick({Control::RIGHT});
    const bool clicks = listener.Played().Sounds().Starts(Sound::CURSOR);
    listener.Play(Script().Wait(12));
    return clicks;
  };
  CHECK(listener.TunesHeard() == 1);
  CHECK(turn());
  REQUIRE(!options().music);
  CHECK(listener.Number() == -1);
  CHECK(turn());
  REQUIRE(options().music);
  CHECK(listener.Number() == Tune::MENU);
  CHECK(listener.TunesHeard() == 2);
  listener.Play(Script().Press(Control::DOWN));
  // Turning the effects off still clicks, and the music goes on.
  CHECK(turn());
  REQUIRE(!options().soundEffects);
  CHECK(listener.Number() == Tune::MENU);
  CHECK(listener.TunesHeard() == 2);
  // They aren't heard yet in the tick that turns them on.
  CHECK(!turn());
  REQUIRE(options().soundEffects);
  CHECK(listener.TunesHeard() == 2);
}

TEST_CASE("the course demo's machine is heard, without its engine") {
  Listener listener;
  listener.WaitFor<ace::game::CourseDemoScreen>();
  CHECK(listener.Number() == Tune::FIRST_COURSE + 3);
  int pads = 0;
  while (std::holds_alternative<ace::game::CourseDemoScreen>(
      listener.Played().CurrentScreen())) {
    const TickSounds& sounds = listener.Played().Sounds();
    CHECK(!sounds.Engine().has_value());
    pads += sounds.Starts(Sound::ZONE) ? 1 : 0;
    listener.Tick();
  }
  CHECK(pads > 0);
}
