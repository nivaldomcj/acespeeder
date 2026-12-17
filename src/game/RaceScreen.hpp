#pragma once

#include "game/CameraBehind.hpp"
#include "game/Car.hpp"
#include "game/CarLook.hpp"
#include "game/CarPicture.hpp"
#include "game/Controls.hpp"
#include "game/Course.hpp"
#include "game/Fingerprint.hpp"
#include "game/Motion.hpp"
#include "game/RaceSetup.hpp"
#include "game/RoadRide.hpp"

#include <cstdint>
#include <optional>

namespace ace::game {

  // A race, or a replay of one. Until the rules of a race are ported, it
  // starts at the line without a fly-by, the player drives alone, going back
  // quits it at once, and it ends with the last lap, with the time, or on
  // the ground below the course. Until replays are ported, a ride stands in
  // for them, which the button quits too. Original: 0x411870.
  class RaceScreen {
  public:
    enum class End : std::uint8_t { FINISHED, FAILED, QUIT };

    RaceScreen(const Course& course, const RaceSetup& setup);

    // Returns how the race went, in the tick it is over.
    std::optional<End> Advance(const Course& course, const Controls& controls);

    [[nodiscard]] int Ticks() const;
    [[nodiscard]] const Car& PlayersCar() const;
    [[nodiscard]] const Motion& Camera() const;
    // The player's car part of the way (0 to 1) to the last tick.
    [[nodiscard]] CarPicture PictureOfCar(float part) const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    std::optional<End> Drive(const Course& course, const Controls& controls);
    std::optional<End> Fall();

    int ticks = 0;
    Car car;
    CarLook look;
    CameraBehind camera;
    // Since the car lies on the ground below the course.
    int ticksOnGround = 0;
    // Only in a replay.
    std::optional<RoadRide> ride;
  };

}  // namespace ace::game
