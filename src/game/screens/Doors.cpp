#include "game/screens/Doors.hpp"

#include "game/screens/Easing.hpp"

#include <cmath>

namespace ace::game {

  namespace {

    // Open, each half is this much higher or lower than shut.
    constexpr double TRAVEL = 80.0;

    constexpr float AHEAD = 50.0f;
    // They face the camera.
    constexpr math::Orientation FACING{
        .right = {.x = -1.0f},
        .forward = {.z = -1.0f},
    };

  }  // namespace

  void Doors::Advance() {
    before = now;
    areShown = false;
  }

  void Doors::Stay() {
    before = now;
  }

  void Doors::Open(double time) {
    constexpr double PACE = 0.015;
    const double height = SlideOpen(time * PACE);
    MoveTo(height);
    areShown = height < 1.0;
  }

  void Doors::Close(double time) {
    constexpr double PACE = 0.008;
    MoveTo(Bounce(time * PACE));
    areShown = true;
  }

  void Doors::Shut() {
    constexpr float PACE = 3.0f;
    now = std::fmax(now - PACE, SHUT);
    areShown = true;
  }

  void Doors::MoveTo(double height) {
    now = static_cast<float>(height * TRAVEL + SHUT);
  }

  bool Doors::AreShown() const {
    return areShown;
  }

  std::array<math::Pose, 2> Doors::At(float part,
                                      const math::Pose& camera) const {
    const float height = before + part * (now - before);
    const auto half = [&camera](float y) {
      return ToWorld(
          {
              .position = {.y = y, .z = AHEAD},
              .orientation = FACING,
          },
          camera);
    };
    return {half(height), half(-height)};
  }

  void Doors::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(areShown);
    fingerprint.Add(now);
    fingerprint.Add(before);
  }

}  // namespace ace::game
