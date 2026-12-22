#pragma once

#include "game/base/Fingerprint.hpp"
#include "game/course/Course.hpp"

#include <vector>

namespace ace::game {

  // A race's time, in seconds, as the original keeps it: each race tick
  // adds 0.033 to the race and to the lap the player's car is on, but the
  // tick that finishes the race adds nothing, so the clock shows one tick
  // less than the race took. Original: the player's car's fields from
  // +0xf0, added to at 0x411eed in Race_Update.
  class RaceClock {
  public:
    // One more tick on lap (from 1; 0 counts for the race only).
    void Tick(int lap);

    [[nodiscard]] double Time() const;

    // How much is left of the course's limit: below 0 once it has passed.
    [[nodiscard]] double TimeLeft(const Course& course) const;

    // The time of one lap, counted from 1; 0 for one not driven.
    [[nodiscard]] double LapTime(int lap) const;

    // The quickest of the course's laps, or the race's time if that is
    // less. Original: 0x407920.
    [[nodiscard]] double BestLap(const Course& course) const;

    void AddTo(Fingerprint& fingerprint) const;

  private:
    double time = 0.0;
    // Lap 1 first.
    std::vector<double> laps;
  };

}  // namespace ace::game
