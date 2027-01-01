#pragma once

#include "game/base/Fingerprint.hpp"
#include "game/car/CarState.hpp"
#include "game/car/Walls.hpp"
#include "game/course/Course.hpp"
#include "math/space/Vector3.hpp"

#include <optional>

namespace ace::game {

  // What a car is told to do in one tick. The original has no brake.
  struct CarInput {
    bool button = false;
    bool left = false;
    bool right = false;
    // Takes the thrust away, also while the button is held.
    bool brake = false;

    void AddTo(Fingerprint& fingerprint) const {
      fingerprint.Add(button);
      fingerprint.Add(left);
      fingerprint.Add(right);
      fingerprint.Add(brake);
    }

    bool operator==(const CarInput&) const = default;
  };

  // What happened to a car in one tick, for sounds and sparks.
  struct CarEvents {
    WallHit hit = WallHit::NONE;
    // Where the hit's sparks start, in the car's own directions, if it hit
    // something.
    math::Vector3 sparksFrom;
    bool isInZone = false;
    bool hasLanded = false;
    // Not when it passes the start for the first time.
    bool hasFinishedLap = false;

    bool operator==(const CarEvents&) const = default;
  };

  // Another car that came too close and pushed this one away.
  struct Bump {
    // From this car to the other one, before the push, and how long that
    // is: under 40 units.
    math::Vector3 toOther;
    float distance = 0.0f;
    // How far the push moved this car: away from the other one, until they
    // are 40 units apart.
    math::Vector3 push;

    bool operator==(const Bump&) const = default;
  };

  // One machine on the course: how it drives, hits, jumps and falls.
  class Car {
  public:
    explicit Car(const CarState& state) : state(state) {}

    // Stands in the middle of the road, so far along the course (segment +
    // how far along it), and goes where it is told. Original: 0x4048c0,
    // which also has every car drive itself: LineUp (Grid.hpp) does that.
    Car(const Course& course, float position, int machine, float power);

    // The flying start of a race, on the first lap. Original: 0x404a80.
    void Launch(const Course& course);

    // The player takes the wheel: from now on the car is this machine, turns
    // this sharply (CarState::steeringPercent), is this strong
    // (CarState::strength) and goes where the keys say.
    // Original: 0x411a65, in Race_Update.
    void TakeWheel(int machine, int steeringPercent = ORIGINAL_STEERING,
                   const std::optional<MachineStrength>& strength = {});

    // The race is over: the car drives itself again, as machine 0, which
    // only its flame shows. Original: 0x411e72, in Race_Update.
    void LetGo();

    // Original: 0x404b80, and what follows it in every tick, the first half
    // of 0x407310.
    CarEvents Advance(const Course& course, const CarInput& input);

    // Falls for one tick, once it is off the course. Returns whether it has
    // reached the ground. Original: 0x406e80.
    bool Fall();

    // The player's car meets another one, which stays as it is. Closer
    // than 40 units, it is sent off the other way and pushed back out.
    // Original: 0x407050, for one of the others.
    std::optional<Bump> PushedBy(const Course& course, const Car& other);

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
    // Steers toward the middle of the road a little ahead and returns the
    // push that takes it there, with the pull added.
    math::Vector3 DriveItself(const Course& course, const math::Vector3& pull);
    // How the road, or the ground far below it, pulls at the car.
    [[nodiscard]] math::Vector3 Pull(const Course& course) const;
    bool LandOrTakeOff(const Course& course);
    void SettleOnRoad(const Course& course);

    CarState state;
  };

}  // namespace ace::game
