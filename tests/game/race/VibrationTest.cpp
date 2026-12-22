#include "game/race/Sounds.hpp"
#include "game/race/Vibration.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using ace::game::Motors;
using ace::game::Sound;
using ace::game::TickSounds;
using ace::game::Vibration;

namespace {

  constexpr Motors STILL;
  // To the left and to the right, as far as most crashes are heard.
  constexpr int LEFT = -3200;
  constexpr int RIGHT = 3200;

  TickSounds Of(Sound sound) {
    TickSounds sounds;
    sounds.Start(sound);
    return sounds;
  }

  TickSounds CrashAt(int pan) {
    TickSounds sounds;
    sounds.StartCrash(pan);
    return sounds;
  }

  Motors After(const TickSounds& sounds) {
    Vibration vibration;
    vibration.Follow(sounds);
    return vibration.Now();
  }

  // How many ticks it is felt, the first one too.
  int TicksOf(const TickSounds& sounds) {
    Vibration vibration;
    vibration.Follow(sounds);
    int ticks = 0;
    while (vibration.Now() != STILL && ticks < 1000) {
      vibration.Follow({});
      ++ticks;
    }
    return ticks;
  }

}  // namespace

TEST_CASE("a crash is felt most on its side") {
  const Motors left = After(CrashAt(LEFT));
  const Motors right = After(CrashAt(RIGHT));
  const Motors middle = After(CrashAt(0));
  // The strong motor is in the left hand, the light one in the right.
  CHECK(left.strong > middle.strong);
  CHECK(left.light < middle.light);
  CHECK(right.light > middle.light);
  CHECK(right.strong < middle.strong);
  CHECK(middle.strong > 0.0f);
  CHECK(middle.light > 0.0f);
  // Farther than that there is nothing more to give.
  CHECK(After(CrashAt(9000)) == right);
  CHECK(After(CrashAt(-9000)) == left);
}

TEST_CASE("landings, zones and the explosion are felt too") {
  for (const Sound sound : {Sound::LANDING, Sound::ZONE, Sound::EXPLOSION}) {
    const Motors motors = After(Of(sound));
    CHECK((motors.strong > 0.0f || motors.light > 0.0f));
    CHECK(motors.strong <= 1.0f);
    CHECK(motors.light <= 1.0f);
  }
  // Nothing is felt as long or as strongly as the end of the machine.
  for (const Sound sound : {Sound::LANDING, Sound::ZONE, Sound::CRASH}) {
    CHECK(TicksOf(Of(Sound::EXPLOSION)) > TicksOf(Of(sound)));
    CHECK(After(Of(Sound::EXPLOSION)).strong >= After(Of(sound)).strong);
  }
}

TEST_CASE("what only sounds is not felt") {
  for (const Sound sound : {
           Sound::CURSOR,
           Sound::BACK,
           Sound::LAP,
           Sound::CONFIRM,
           Sound::TIME_WARNING,
       }) {
    CHECK(After(Of(sound)) == STILL);
  }
  // Little power warns until the race is over: that would never end.
  TickSounds warning;
  warning.LoopPowerWarning();
  CHECK(After(warning) == STILL);
  TickSounds engine;
  engine.LoopEngine({});
  CHECK(engine.Engine().has_value());
  CHECK(After(engine) == STILL);
}

TEST_CASE("a vibration dies down by itself") {
  Vibration vibration;
  CHECK(vibration.Now() == STILL);
  vibration.Follow(Of(Sound::EXPLOSION));
  Motors before = vibration.Now();
  REQUIRE(before != STILL);
  int ticks = 0;
  while (vibration.Now() != STILL) {
    REQUIRE(++ticks < 60);
    vibration.Follow({});
    CHECK(vibration.Now().strong <= before.strong);
    CHECK(vibration.Now().light <= before.light);
    before = vibration.Now();
  }
  vibration.Follow({});
  CHECK(vibration.Now() == STILL);
}

TEST_CASE("a scrape along a wall holds steady and does not add up") {
  Vibration vibration;
  REQUIRE(After(CrashAt(LEFT)) != STILL);
  for (int tick = 0; tick < 50; ++tick) {
    vibration.Follow(CrashAt(LEFT));
    CHECK(vibration.Now() == After(CrashAt(LEFT)));
  }
  // From wall to wall: the other side takes over at once.
  vibration.Follow(CrashAt(RIGHT));
  CHECK(vibration.Now().light == After(CrashAt(RIGHT)).light);
}

TEST_CASE("of two things at once the stronger is felt") {
  TickSounds both = Of(Sound::LANDING);
  both.StartCrash(RIGHT);
  const Motors landing = After(Of(Sound::LANDING));
  const Motors crash = After(CrashAt(RIGHT));
  REQUIRE(landing != STILL);
  REQUIRE(crash != STILL);
  CHECK(After(both).strong == std::max(landing.strong, crash.strong));
  CHECK(After(both).light == std::max(landing.light, crash.light));
}

TEST_CASE("a stopped vibration does not come back") {
  Vibration vibration;
  vibration.Follow(Of(Sound::EXPLOSION));
  REQUIRE(vibration.Now() != STILL);
  vibration.Stop();
  CHECK(vibration.Now() == STILL);
  vibration.Follow({});
  CHECK(vibration.Now() == STILL);
  vibration.Follow(Of(Sound::LANDING));
  CHECK(vibration.Now() == After(Of(Sound::LANDING)));
}
