#include "game/race/Particles.hpp"

#include "math/numbers/Trigonometry.hpp"

namespace ace::game {

  namespace {

    // The original has room for so many; a new one takes the oldest's.
    constexpr std::size_t MOST = 50;

    void Add(std::vector<Particle>& particles, const Particle& particle) {
      if (particles.size() == MOST) {
        particles.erase(particles.begin());
      }
      particles.push_back(particle);
    }

    void Age(std::vector<Particle>& particles, int life) {
      for (Particle& particle : particles) {
        ++particle.age;
        particle.before = particle.place;
      }
      std::erase_if(particles, [life](const Particle& particle) {
        return particle.age > life;
      });
    }

    double AnyAngle(Random& random) {
      constexpr double TURN = 6.2831853;
      return random.Fraction() * TURN;
    }

  }  // namespace

  void Sparks::Throw(const math::Vector3& from, int count, Random& random) {
    for (int i = 0; i < count; ++i) {
      const double x = math::Cos(AnyAngle(random));
      const double z = math::Sin(AnyAngle(random));
      const double y = (math::Cos(AnyAngle(random)) + 1.5) * 2.0;
      Add(sparks, {
                      .place = from,
                      .before = from,
                      .velocity = math::VectorOf(x, y, z),
                  });
    }
  }

  void Sparks::Advance() {
    constexpr float SPEED_KEPT = 0.98f;
    // Down, and back from the machine.
    constexpr math::Vector3 PULL{.y = -0.3f, .z = -0.2f};
    Age(sparks, LIFE);
    for (Particle& spark : sparks) {
      spark.velocity = SPEED_KEPT * spark.velocity + PULL;
      spark.place = spark.place + spark.velocity;
    }
  }

  const std::vector<Particle>& Sparks::Flying() const {
    return sparks;
  }

  void Smoke::Puff(const math::Vector3& place) {
    // One after another around the machine.
    constexpr double AWAY = 10.0;
    const double angle = count * 2.0;
    const math::Vector3 from =
        place +
        math::VectorOf(math::Sin(angle) * AWAY, 0.0, math::Cos(angle) * AWAY);
    count = (count + 1) % static_cast<int>(MOST);
    Add(puffs, {.place = from, .before = from});
  }

  void Smoke::Advance(Random& random) {
    constexpr double RISE = 5.0;
    constexpr double DRIFT = 2.0;
    Age(puffs, LIFE);
    for (Particle& puff : puffs) {
      puff.place =
          puff.place + math::VectorOf(math::Sin(AnyAngle(random)) * DRIFT, RISE,
                                      math::Cos(AnyAngle(random)) * DRIFT);
    }
  }

  const std::vector<Particle>& Smoke::Puffs() const {
    return puffs;
  }

}  // namespace ace::game
