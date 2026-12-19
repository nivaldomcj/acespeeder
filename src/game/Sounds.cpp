#include "game/Sounds.hpp"

#include "game/Walls.hpp"

#include <cmath>

namespace ace::game {

  // Original: in Car_Update, 0x404b80.
  void TickSounds::Start(const Course& course, const CarState& car,
                         const CarEvents& events) {
    if (events.isInZone) {
      Start(Sound::ZONE);
    }
    if (const auto wall = TowardsWall(course, car, events.hit)) {
      StartCrash(PanTowards(*wall, car.pose.orientation));
    } else if (events.hit == WallHit::CEILING) {
      StartCrash(0);
    }
    if (events.hasFinishedLap) {
      Start(Sound::LAP);
    }
    if (events.hasLanded) {
      Start(Sound::LANDING);
    }
  }

  // Original: 0x404f8f.
  void TickSounds::LoopEngine(const CarState& car) {
    constexpr float RATE = 20'000.0f;
    constexpr float LOWEST_RATE = 3'000.0f;
    constexpr float PAN = -25'000.0f;
    engine = {
        .rate = static_cast<int>(car.thrust * RATE + LOWEST_RATE),
        .pan = static_cast<int>(car.steering * PAN),
    };
  }

  // Original: 0x405a1c. It looks from where the machine was a tick before, so
  // this is what its walls come to on average, of at most 9,000. Its bumps use
  // the world's axes instead, the wrong way round and farther than a pan can
  // go (0x407191).
  int PanTowards(const math::Vector3& direction,
                 const math::Orientation& machine) {
    constexpr double FARTHEST = 3'200.0;
    const math::Vector3 seen = ToLocal(direction, machine);
    const double length =
        std::sqrt(double{seen.x} * seen.x + double{seen.z} * seen.z);
    return length > 0.0 ? static_cast<int>(seen.x / length * FARTHEST) : 0;
  }

}  // namespace ace::game
