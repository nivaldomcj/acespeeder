#include "game/RaceScreen.hpp"

namespace ace::game {

  RaceScreen::RaceScreen(const Course& course) : ride(course) {}

  std::optional<RaceScreen::End> RaceScreen::Advance(const Course& course,
                                                     const Controls& controls) {
    constexpr double SECONDS_PER_TICK = 0.033;
    constexpr double TIME_FACTOR = 1.5;
    constexpr double SECONDS_PAST = 2.0;
    ++ticks;
    ride.Advance(course, controls);
    if (controls.IsPressed(Control::BACK)) {
      return End::QUIT;
    }
    if (controls.IsPressed(Control::BUTTON)) {
      return End::FINISHED;
    }
    if (ticks * SECONDS_PER_TICK >
        course.baseTime * TIME_FACTOR + SECONDS_PAST) {
      return End::FAILED;
    }
    return std::nullopt;
  }

  int RaceScreen::Ticks() const {
    return ticks;
  }

  const RoadRide& RaceScreen::Ride() const {
    return ride;
  }

  void RaceScreen::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(ticks);
    ride.AddTo(fingerprint);
  }

}  // namespace ace::game
