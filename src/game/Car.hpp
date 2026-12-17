#pragma once

#include "game/CarState.hpp"
#include "game/Course.hpp"
#include "game/Fingerprint.hpp"
#include "game/Walls.hpp"

namespace ace::game {

  // What a car is told to do in one tick. There is no brake.
  struct CarInput {
    bool button = false;
    bool left = false;
    bool right = false;

    bool operator==(const CarInput&) const = default;
  };

  // What happened to a car in one tick, for sounds and sparks.
  struct CarEvents {
    WallHit hit = WallHit::NONE;
    bool isInZone = false;
    bool hasLanded = false;
    // Not when it passes the start for the first time.
    bool hasFinishedLap = false;

    bool operator==(const CarEvents&) const = default;
  };

  // One machine on the course: how it drives, hits, jumps and falls.
  class Car {
  public:
    explicit Car(const CarState& state) : state(state) {}

    // Stands in the middle of the road, so far along the course (segment +
    // how far along it). Original: 0x4048c0.
    Car(const Course& course, float position, int machine, float power);

    // The flying start of a race, on the first lap. Original: 0x404a80.
    void Launch(const Course& course);

    // Original: 0x404b80, and what follows it in every tick, the first half
    // of 0x407310.
    CarEvents Advance(const Course& course, const CarInput& input);

    // Falls for one tick, once it is off the course. Returns whether it has
    // reached the ground. Original: 0x406e80.
    bool Fall();

    // How hard it pushes: 1 is its machine's best. The flying start gives
    // weaker machines a little more than that for a moment.
    [[nodiscard]] float Push() const;

    [[nodiscard]] const CarState& State() const {
      return state;
    }

    void AddTo(Fingerprint& fingerprint) const {
      state.AddTo(fingerprint);
    }

  private:
    void ThrustAndSteer(const CarInput& input);
    CarEvents Drive(const Course& course, const CarInput& input);
    // How the road, or the ground far below it, pulls at the car.
    [[nodiscard]] math::Vector3 Pull(const Course& course) const;
    bool LandOrTakeOff(const Course& course);
    void SettleOnRoad(const Course& course);

    CarState state;
  };

}  // namespace ace::game
