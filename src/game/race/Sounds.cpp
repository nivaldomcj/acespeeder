#include "game/race/Sounds.hpp"

#include <cmath>

namespace ace::game {

  // Original: in Car_Update, 0x404b80.
  void TickSounds::Start(const CarEvents& events) {
    // From where the sparks start, as far as a pan goes at 20 to the side.
    // The ceiling's start in the middle. Original: 0x405a82.
    constexpr double PAN = 450.0;
    if (events.isInZone) {
      Start(Sound::ZONE);
    }
    if (events.hit == WallHit::LEFT || events.hit == WallHit::RIGHT ||
        events.hit == WallHit::CEILING) {
      StartCrash(static_cast<int>(events.sparksFrom.x * PAN));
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

  // As far to the side as the original's wall crashes go on average, of at
  // most 9,000. The original's own bumps use the world's axes, the wrong way
  // round and farther than a pan can go (0x407191).
  int PanTowards(const math::Vector3& direction,
                 const math::Orientation& machine) {
    constexpr double FARTHEST = 3'200.0;
    const math::Vector3 seen = ToLocal(direction, machine);
    const double length =
        std::sqrt(double{seen.x} * seen.x + double{seen.z} * seen.z);
    return length > 0.0 ? static_cast<int>(seen.x / length * FARTHEST) : 0;
  }

}  // namespace ace::game
