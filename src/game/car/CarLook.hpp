#pragma once

#include "game/base/Fingerprint.hpp"
#include "game/base/Motion.hpp"
#include "game/base/Random.hpp"
#include "game/car/Car.hpp"
#include "game/car/CarPicture.hpp"
#include "game/course/Course.hpp"
#include "math/space/Pose.hpp"

#include <cstdint>
#include <optional>

namespace ace::game {

  // Where a shadow lies on the road, just below the machines.
  constexpr float SHADOW_HEIGHT = 18.0f;

  // How a car is drawn: it leans into its turns, bobs, dips when it lands
  // and shakes after a hit, none of which the car itself knows. What is
  // random here has its own numbers, so that looks never change a race.
  // Original: 0x407310, the second half.
  class CarLook {
  public:
    // Three random numbers from 0 to just under 1.
    struct Chance {
      float bob = 0.0f;
      float right = 0.0f;
      float forward = 0.0f;
    };

    struct Poses {
      math::Pose machine;
      std::optional<math::Pose> shadow;
    };

    // screenTime is the screen's own clock (Ticks.hpp).
    static Poses PosesOf(const Course& course, const CarState& car,
                         double screenTime, const Chance& chance);

    // seed: for its random numbers.
    CarLook(const Course& course, const Car& car, std::uint64_t seed = 1);

    // Follows the car after each of its ticks; ticks is how long the screen
    // has been running.
    void Advance(const Course& course, const Car& car, int ticks);

    // While the car falls it is drawn as it is.
    void Fall(const Car& car);

    // For a tick in which the car doesn't move.
    void Stay();

    [[nodiscard]] CarPicture At(float part) const;

    void AddTo(Fingerprint& fingerprint) const;

  private:
    void FollowShadow(const std::optional<math::Pose>& next);

    Motion machine;
    std::optional<Motion> shadow;
    float push = 0.0f;
    Random random;
  };

}  // namespace ace::game
