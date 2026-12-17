#pragma once

#include "game/CarPicture.hpp"
#include "game/Controls.hpp"
#include "game/Course.hpp"
#include "game/Fingerprint.hpp"
#include "game/Motion.hpp"
#include "game/RoadRide.hpp"

namespace ace::game {

  // Shows a course while the menu is left alone. For now a ride; what the
  // original's camera does comes with the cameras. Original: 0x415ef0.
  class CourseDemoScreen {
  public:
    explicit CourseDemoScreen(const Course& course);

    // Returns true in the tick it is over.
    bool Advance(const Course& course, const Controls& controls);

    [[nodiscard]] int Ticks() const;
    [[nodiscard]] const Motion& Camera() const;
    // The car part of the way (0 to 1) to the last tick.
    [[nodiscard]] CarPicture PictureOfCar(float part) const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    static constexpr int LENGTH = 2063;

    int ticks = 0;
    // Sooner once the player wants to leave.
    int end = LENGTH;
    RoadRide ride;
  };

}  // namespace ace::game
