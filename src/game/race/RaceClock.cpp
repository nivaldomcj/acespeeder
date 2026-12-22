#include "game/race/RaceClock.hpp"

#include <algorithm>
#include <cstddef>

namespace ace::game {

  namespace {

    // Original: 0x449578.
    constexpr double SECONDS_PER_TICK = 0.033;

    // Original: 0x417e50, in Course_Setup.
    constexpr double TIME_FACTOR = 1.5;

  }  // namespace

  void RaceClock::Tick(int lap) {
    time += SECONDS_PER_TICK;
    if (lap < 1) {
      return;
    }
    const auto index = static_cast<std::size_t>(lap - 1);
    if (index >= laps.size()) {
      laps.resize(index + 1, 0.0);
    }
    laps.at(index) += SECONDS_PER_TICK;
  }

  double RaceClock::Time() const {
    return time;
  }

  double RaceClock::TimeLeft(const Course& course) const {
    return course.baseTime * TIME_FACTOR - time;
  }

  double RaceClock::LapTime(int lap) const {
    const auto index = static_cast<std::size_t>(lap - 1);
    return lap >= 1 && index < laps.size() ? laps.at(index) : 0.0;
  }

  double RaceClock::BestLap(const Course& course) const {
    double best = time;
    for (int lap = 1; lap <= course.laps; ++lap) {
      best = std::min(best, LapTime(lap));
    }
    return best;
  }

  void RaceClock::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(time);
    fingerprint.Add(laps.size());
    for (const double lap : laps) {
      fingerprint.Add(lap);
    }
  }

}  // namespace ace::game
