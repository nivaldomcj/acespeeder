#pragma once

#include "game/Controls.hpp"
#include "game/Course.hpp"
#include "game/Fingerprint.hpp"
#include "game/RoadRide.hpp"

#include <cstdint>
#include <optional>

namespace ace::game {

  // A race, or a replay of one. Until the race itself is ported, a ride
  // stands in for it, and the player says how it ends: the button finishes
  // it, going back quits it, and it fails when the time is up.
  // Original: 0x411870.
  class RaceScreen {
  public:
    enum class End : std::uint8_t { FINISHED, FAILED, QUIT };

    explicit RaceScreen(const Course& course);

    // Returns how the race went, in the tick it is over.
    std::optional<End> Advance(const Course& course, const Controls& controls);

    [[nodiscard]] int Ticks() const;
    [[nodiscard]] const RoadRide& Ride() const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    int ticks = 0;
    RoadRide ride;
  };

}  // namespace ace::game
