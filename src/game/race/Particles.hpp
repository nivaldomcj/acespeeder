#pragma once

#include "game/base/Random.hpp"
#include "math/space/Vector3.hpp"

#include <vector>

// What flies off a machine that hits something, and what rises from one that
// is wrecked. They only show: no race goes another way because of them.
namespace ace::game {

  struct Particle {
    math::Vector3 place;
    // Where it was before the last tick.
    math::Vector3 before;
    math::Vector3 velocity;
    // In ticks.
    int age = 0;

    // Part of the way (0 to 1) from the last tick but one to the last.
    [[nodiscard]] math::Vector3 At(float part) const {
      return Mix(before, place, part);
    }
  };

  // Sparks fly along with the machine: their places are in its own
  // directions and seen from it. Original: 0x411400 and 0x411360.
  class Sparks {
  public:
    static constexpr int LIFE = 25;

    void Throw(const math::Vector3& from, int count, Random& random);
    void Advance();
    [[nodiscard]] const std::vector<Particle>& Flying() const;

  private:
    std::vector<Particle> sparks;
  };

  // Smoke rises where it came out. Original: 0x41f950 and 0x41f8a0.
  class Smoke {
  public:
    static constexpr int LIFE = 40;

    void Puff(const math::Vector3& place);
    void Advance(Random& random);
    [[nodiscard]] const std::vector<Particle>& Puffs() const;

  private:
    std::vector<Particle> puffs;
    int count = 0;
  };

}  // namespace ace::game
