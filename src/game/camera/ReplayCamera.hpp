#pragma once

#include "game/base/Fingerprint.hpp"
#include "game/base/Random.hpp"
#include "game/car/CarState.hpp"
#include "game/course/Course.hpp"
#include "math/space/Pose.hpp"
#include "math/space/Vector3.hpp"

#include <array>
#include <cstdint>

namespace ace::game {

  // Shows a replay as if it were filmed: shot after shot, each for some
  // 5,000 units of road, one of seven kinds picked at random. It always looks
  // at the player's car. Original: 0x4033d0 and 0x403fb0.
  class ReplayCamera {
  public:
    enum class Shot : std::uint8_t {
      // Runs along above the road.
      RUN,
      // Stands above the road.
      STAND,
      // Rides beside the car.
      BESIDE,
      // Flies a curve beside the road.
      CURVE,
      // Comes down from high above the road.
      DIVE,
      // Rides with the car and goes around it.
      AROUND,
      // Spirals in on the car.
      SPIRAL,
    };
    static constexpr int SHOTS = 7;
    // The ground is at 0.
    static constexpr float LOWEST = 20.0f;

    explicit ReplayCamera(const Random& random);

    // Picks the first shot, at the flying start.
    void Start(const Course& course, const CarState& car);

    // One tick: the car has moved. Returns whether a new shot began.
    bool Advance(const Course& course, const CarState& car);

    [[nodiscard]] Shot CurrentShot() const;
    [[nodiscard]] const math::Pose& Place() const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    // How a shot's piece of the road lies to the car.
    enum class Piece : std::uint8_t { AROUND, AHEAD, BEHIND };

    void Pick(const Course& course, const CarState& car, Piece piece);
    void PickPoints(const Course& course);
    // A random number from lowest up to just under highest.
    float Anywhere(double lowest, double highest);
    // A point across the middle of the road, this high above it.
    math::Vector3 AboveRoad(const Course& course, float position, float height);
    // Where the shot has the camera, part of the way through.
    [[nodiscard]] math::Vector3 PointAt(const Course& course,
                                        const CarState& car, float part) const;

    Random random;
    Shot shot = Shot::RUN;
    // The piece of the road it is for: laps times segments, plus segment,
    // plus how far along it.
    float begin = 0.0f;
    float end = 0.0f;
    // In the world, or seen from the car by the road's directions.
    std::array<math::Vector3, 3> points{};
    // Of the spiral: the angle where it begins and how far it turns, and
    // how far away it begins and ends.
    float startAngle = 0.0f;
    float turn = 0.0f;
    float startRadius = 0.0f;
    float endRadius = 0.0f;
    // Since the replay's race began.
    int ticks = 0;
    math::Pose place;
  };

}  // namespace ace::game
