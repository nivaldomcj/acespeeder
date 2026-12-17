#include "game/CourseDemoScreen.hpp"

#include "game/Ticks.hpp"

#include <algorithm>

namespace ace::game {

  CourseDemoScreen::CourseDemoScreen(const Course& course) : ride(course) {}

  bool CourseDemoScreen::Advance(const Course& course,
                                 const Controls& controls) {
    if (controls.IsPressed(Control::BUTTON)) {
      end = std::min(end, ticks + CLOSING_TICKS);
    }
    ride.Advance(course, controls);
    const bool isOver = ticks >= end;
    ++ticks;
    return isOver;
  }

  int CourseDemoScreen::Ticks() const {
    return ticks;
  }

  const RoadRide& CourseDemoScreen::Ride() const {
    return ride;
  }

  void CourseDemoScreen::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(ticks);
    fingerprint.Add(end);
    ride.AddTo(fingerprint);
  }

}  // namespace ace::game
