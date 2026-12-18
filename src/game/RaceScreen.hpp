#pragma once

#include "game/CameraBehind.hpp"
#include "game/Car.hpp"
#include "game/CarLook.hpp"
#include "game/CarPicture.hpp"
#include "game/Controls.hpp"
#include "game/Course.hpp"
#include "game/Fingerprint.hpp"
#include "game/Grid.hpp"
#include "game/Motion.hpp"
#include "game/RaceSetup.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace ace::game {

  // A race, or a replay of one: the fly-by, in which all eight cars drive
  // themselves from the grid until the player's crosses the line, then the
  // race from a flying start. Until the rules of a race are ported, going
  // back quits it at once, and it ends with the last lap, with the time, or
  // on the ground below the course. Until replays are ported, the player's
  // car goes on driving itself in one, and the button quits it too.
  // Original: 0x411870.
  class RaceScreen {
  public:
    enum class End : std::uint8_t { FINISHED, FAILED, QUIT };

    // seed: for what only shows, such as the machines the others show.
    RaceScreen(const Course& course, const RaceSetup& setup,
               std::uint64_t seed);

    // Returns how the race went, in the tick it is over.
    std::optional<End> Advance(const Course& course, const Controls& controls);

    // Since the screen started.
    [[nodiscard]] int Ticks() const;
    [[nodiscard]] bool IsFlyingBy() const;
    // Since the flying start.
    [[nodiscard]] int RaceTicks() const;
    // The player's first.
    [[nodiscard]] const std::vector<Car>& Cars() const;
    [[nodiscard]] const Car& PlayersCar() const;
    // The player's, from 1. Original: 0x407280.
    [[nodiscard]] int PlaceInRace(const Course& course) const;
    [[nodiscard]] const Motion& Camera() const;
    // The player's car part of the way (0 to 1) to the last tick.
    [[nodiscard]] CarPicture PictureOfCar(float part) const;
    // The same for any car, the player's being car 0, and the machine it
    // shows, from 0.
    [[nodiscard]] CarPicture PictureOf(int car, float part) const;
    [[nodiscard]] int MachineOf(int car) const;
    // Those of the last tick, for the crash's sound and sparks.
    [[nodiscard]] const std::vector<Bump>& Bumps() const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    void FlyBy(const Course& course, const Controls& controls);
    std::optional<End> Drive(const Course& course, const Controls& controls);
    std::optional<End> Fall();
    // One tick of all eight, each followed by its look.
    void AdvanceCars(const Course& course, const CarInput& input);

    bool isReplay = false;
    int ticks = 0;
    bool isFlyingBy = true;
    int raceTicks = 0;
    std::vector<Car> cars;
    std::vector<CarLook> looks;
    // What each shows: the player's chosen one, the others' picked at
    // random. They drive as machine 7 until the player takes the wheel.
    std::array<int, CARS> machines{};
    CameraBehind camera;
    // Since the car lies on the ground below the course.
    int ticksOnGround = 0;
    // Only shows: the game goes on without it.
    std::vector<Bump> bumps;
  };

}  // namespace ace::game
