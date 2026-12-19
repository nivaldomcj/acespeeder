#pragma once

#include "game/Car.hpp"
#include "game/CarLook.hpp"
#include "game/CarPicture.hpp"
#include "game/Controls.hpp"
#include "game/Course.hpp"
#include "game/CourseDressing.hpp"
#include "game/Fingerprint.hpp"
#include "game/Motion.hpp"
#include "game/PlayersCamera.hpp"

#include <cstdint>

namespace ace::game {

  // Shows a course while the menu is left alone: the player's machine
  // drives itself round it. Until the demo's own cameras are ported, it is
  // seen from the player's. Original: 0x415ef0.
  class CourseDemoScreen {
  public:
    // seed: for what only shows.
    explicit CourseDemoScreen(const Course& course, std::uint64_t seed = 1);

    // Returns true in the tick it is over.
    bool Advance(const Course& course, const Controls& controls);

    [[nodiscard]] int Ticks() const;
    [[nodiscard]] const Motion& Camera() const;
    [[nodiscard]] const Car& PlayersCar() const;
    // The car part of the way (0 to 1) to the last tick.
    [[nodiscard]] CarPicture PictureOfCar(float part) const;
    [[nodiscard]] const CourseDressing& Dressing() const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    static constexpr int LENGTH = 2063;

    int ticks = 0;
    // Sooner once the player wants to leave.
    int end = LENGTH;
    Car car;
    CarLook look;
    PlayersCamera camera;
    Motion cameraPlace;
    CourseDressing dressing;
  };

}  // namespace ace::game
