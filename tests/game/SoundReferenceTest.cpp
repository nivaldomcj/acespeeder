// What the player's machine sounds like next to the original's, whose own
// code ran in an emulator (analysis/phase2/tracer/sounds.py writes the file
// and says how).
#include "OriginalCars.hpp"
#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "assets/ReplayFile.hpp"
#include "assets/ReplayFolders.hpp"
#include "game/Controls.hpp"
#include "game/RaceScreen.hpp"
#include "game/RaceSetup.hpp"
#include "game/Sounds.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

using ace::game::Course;
using ace::game::CourseNumber;
using ace::game::RaceMode;
using ace::game::RaceScreen;
using ace::game::Replay;
using ace::game::Sound;
using ace::game::TickSounds;
using Phase = ace::game::RaceScreen::Phase;

namespace {

  // One tick of the original's.
  struct Heard {
    static constexpr int NO_PAN = 99'999;

    // A bit for each of its slots, whose numbers are one more than ours.
    std::uint32_t started = 0;
    // Of the last crash into a wall.
    int wallPan = NO_PAN;
    int bumps = 0;
    ace::game::EngineSound engine;

    [[nodiscard]] bool Starts(Sound sound) const {
      return ((started >> (static_cast<std::uint32_t>(sound) + 1U)) & 1U) != 0;
    }
  };

  Heard ReadTick(ace::tests::OriginalFile& file) {
    Heard heard;
    heard.started = static_cast<std::uint32_t>(file.Int());
    heard.wallPan = file.Int();
    heard.bumps = file.Int();
    heard.engine.rate = file.Int();
    heard.engine.pan = file.Int();
    return heard;
  }

  struct Count {
    int ticks = 0;
    int crashes = 0;
    int otherSides = 0;
    double ourPans = 0.0;
    double theirPans = 0.0;
    int bumps = 0;
    int zones = 0;
    int laps = 0;
    int landings = 0;
  };

  void Compare(const RaceScreen& race, const Heard& theirs, Count& count) {
    // Theirs is taken in the middle of a tick: before a wall costs thrust,
    // and before the keys of this tick turn the steering.
    constexpr int NEAR_RATE = 1;
    constexpr double KEPT_AT_WALL = 0.96;
    constexpr int ONE_TURN = 151;
    constexpr int FULL_TURN = 751;
    const TickSounds& ours = race.Sounds();
    for (const Sound sound : {Sound::ZONE, Sound::LAP, Sound::LANDING}) {
      CAPTURE(static_cast<int>(sound));
      REQUIRE(ours.Starts(sound) == theirs.Starts(sound));
    }
    REQUIRE(static_cast<int>(race.Bumps().size()) == theirs.bumps);
    REQUIRE(ours.Starts(Sound::CRASH) ==
            (theirs.Starts(Sound::CRASH) || theirs.bumps > 0));
    if (theirs.wallPan != Heard::NO_PAN && theirs.bumps == 0) {
      // Theirs is measured from where the machine was a tick before: how far
      // it goes to the side depends on the speed, and a few times it is the
      // wrong one.
      count.otherSides += (ours.CrashPan() > 0) == (theirs.wallPan > 0) ? 0 : 1;
      ++count.crashes;
      count.ourPans += std::abs(ours.CrashPan());
      count.theirPans += std::abs(theirs.wallPan);
    }
    // On a ramp's flight theirs stays as it was.
    if (race.CurrentPhase() == Phase::RACE && theirs.engine.rate != 0) {
      const ace::game::EngineSound engine =
          ours.Engine().value_or(ace::game::EngineSound{});
      REQUIRE(engine.rate <= theirs.engine.rate + NEAR_RATE);
      const double least = ours.Starts(Sound::CRASH) ? KEPT_AT_WALL : 1.0;
      REQUIRE(engine.rate >= theirs.engine.rate * least - NEAR_RATE);
      // A ramp straightens the steering at once.
      const int turn = ours.Starts(Sound::ZONE) ? FULL_TURN : ONE_TURN;
      REQUIRE(std::abs(engine.pan - theirs.engine.pan) <= turn);
    }
    ++count.ticks;
    count.bumps += theirs.bumps;
    count.zones += theirs.Starts(Sound::ZONE) ? 1 : 0;
    count.laps += theirs.Starts(Sound::LAP) ? 1 : 0;
    count.landings += theirs.Starts(Sound::LANDING) ? 1 : 0;
  }

}  // namespace

TEST_CASE("the player's machine sounds as the original's through whole races") {
  ace::tests::OriginalFile file("sounds.bin");
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  const auto replays = ace::tests::GameFiles(".dat");
  Count count;
  int races = 0;
  for (; !file.IsAtEnd(); ++races) {
    const int index = file.Int();
    const int flyBy = file.Int();
    const int racing = file.Int();
    const int results = file.Int();
    const CourseNumber number = CourseNumber::At(index);
    const std::string name = ace::assets::ReplayFolders::NameOf(number);
    const auto& bytes = replays.at(name);
    const Replay replay =
        ace::assets::ReadReplay(std::string(bytes.begin(), bytes.end()), name);
    const Course& course = courses.at(static_cast<std::size_t>(index));
    RaceScreen race(course,
                    {
                        .mode = RaceMode::REPLAY,
                        .course = number,
                        .machine = replay.machine,
                    },
                    1, replay);
    const ace::game::Controls nothing;
    for (int tick = 0; tick < flyBy + racing + results; ++tick) {
      CAPTURE(index, tick, flyBy, racing);
      static_cast<void>(race.Advance(course, nothing));
      Compare(race, ReadTick(file), count);
    }
    CHECK(race.CurrentPhase() == Phase::RESULTS);
  }
  CHECK(races == ace::game::COURSES);
  // All of them were heard.
  CHECK(count.crashes > 500);
  CAPTURE(count.ourPans, count.theirPans);
  CHECK(count.otherSides < count.crashes / 20);
  CHECK(std::abs(count.ourPans / count.theirPans - 1.0) < 0.1);
  CHECK(count.bumps > 50);
  CHECK(count.zones > 1000);
  CHECK(count.laps >= races);
  CHECK(count.landings > 100);
}
