#include "game/race/Vibration.hpp"

#include <algorithm>
#include <cmath>

namespace ace::game {

  namespace {

    // A crash in the middle runs both motors like this. To a side, the
    // motor there goes up to its full strength and the other one down.
    constexpr float CRASH_MIDDLE = 0.7f;
    constexpr float CRASH_NEAR = 1.0f;
    constexpr float CRASH_FAR = 0.2f;
    // Farther to the side than most crashes are heard it changes no more.
    constexpr float FARTHEST_PAN = 3'000.0f;

    // side: from -1 for the other side to 1 for the motor's own.
    float CrashOn(float side) {
      const float most = side > 0.0f ? CRASH_NEAR : CRASH_FAR;
      return CRASH_MIDDLE + (most - CRASH_MIDDLE) * std::abs(side);
    }

    Motors CrashAt(int pan) {
      const float side =
          std::clamp(static_cast<float>(pan) / FARTHEST_PAN, -1.0f, 1.0f);
      return {.strong = CrashOn(-side), .light = CrashOn(side)};
    }

  }  // namespace

  void Vibration::Follow(const TickSounds& sounds) {
    for (Knock& knock : knocks) {
      knock.left = std::max(knock.left - 1, 0);
    }
    // The lengths are in ticks, of which 30 make a second.
    if (sounds.Starts(Sound::CRASH)) {
      Start(Kind::CRASH, CrashAt(sounds.CrashPan()), 8);
    }
    if (sounds.Starts(Sound::LANDING)) {
      Start(Kind::LANDING, {.strong = 0.6f, .light = 0.4f}, 6);
    }
    if (sounds.Starts(Sound::ZONE)) {
      Start(Kind::ZONE, {.strong = 0.0f, .light = 0.6f}, 10);
    }
    if (sounds.Starts(Sound::EXPLOSION)) {
      Start(Kind::EXPLOSION, {.strong = 1.0f, .light = 1.0f}, 30);
    }
  }

  void Vibration::Stop() {
    knocks = {};
  }

  Motors Vibration::Now() const {
    Motors now;
    for (const Knock& knock : knocks) {
      const float part =
          static_cast<float>(knock.left) / static_cast<float>(knock.length);
      now.strong = std::max(now.strong, knock.motors.strong * part);
      now.light = std::max(now.light, knock.motors.light * part);
    }
    return now;
  }

  void Vibration::Start(Kind kind, const Motors& motors, int length) {
    knocks.at(static_cast<std::size_t>(kind)) = {
        .motors = motors,
        .length = length,
        .left = length,
    };
  }

}  // namespace ace::game
