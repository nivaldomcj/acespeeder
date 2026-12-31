#include "game/race/Particles.hpp"

#include "math/numbers/Trigonometry.hpp"

#include <algorithm>

namespace ace::game {

  namespace {

    // The original has room for so many; a new one takes the oldest's.
    constexpr std::size_t MOST = 50;

    // A wreck's smoke: how far around the machine it comes out, and how far it
    // rises and drifts in a tick.
    constexpr float WRECK_AWAY = 10.0f;
    constexpr float WRECK_RISE = 5.0f;
    constexpr float WRECK_DRIFT = 2.0f;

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

    // Part of the way (0 to 1) from one to the other, both exact. Not
    // std::lerp, which may round differently on each platform.
    float Between(float from, float to, float part) {
      return (1.0f - part) * from + part * to;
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
    constexpr double AWAY = WRECK_AWAY;
    const double angle = count * 2.0;
    const math::Vector3 from =
        place +
        math::VectorOf(math::Sin(angle) * AWAY, 0.0, math::Cos(angle) * AWAY);
    count = (count + 1) % static_cast<int>(MOST);
    Add(puffs, {.place = from, .before = from});
  }

  void Smoke::Advance(Random& random) {
    constexpr double RISE = WRECK_RISE;
    constexpr double DRIFT = WRECK_DRIFT;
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

  float DamageAt(float power) {
    constexpr float WHOLE = 90.0f;
    return std::clamp((WHOLE - power) / WHOLE, 0.0f, 1.0f);
  }

  void DamageSmoke::Advance(const math::Pose& machine, float damage,
                            Random& random) {
    // It goes along with the machine and falls behind a little: left where
    // it came out, it would fly into the camera.
    constexpr float CARRIED = 0.985f;
    // How often it puffs with the least damage.
    constexpr float SELDOM = 0.25f;
    const math::Vector3 from = last.value_or(machine.position);
    const math::Vector3 step = machine.position - from;
    last = machine.position;
    if (damage > 0.0f) {
      ready += Between(SELDOM, 1.0f, damage);
      if (ready >= 1.0f) {
        ready -= 1.0f;
        // Slowly at first, so that the road stays in sight for long.
        const float strength = damage * damage;
        // From around a place over the machine's back to around its middle.
        const double angle = count * 2.0;
        const double away = Between(7.0f, WRECK_AWAY, strength);
        const double over = Between(6.0f, 0.0f, strength);
        const double back = Between(8.0f, 0.0f, strength);
        count = (count + 1) % static_cast<int>(MOST);
        const math::Vector3 place =
            from + ToWorld(math::VectorOf(math::Sin(angle) * away, over,
                                          math::Cos(angle) * away - back),
                           machine.orientation);
        Add(puffs, {.place = place, .before = place, .strength = strength});
      }
    }
    Age(puffs, LIFE);
    for (Particle& puff : puffs) {
      const double rise = Between(2.2f, WRECK_RISE, puff.strength);
      const double drift = Between(1.4f, WRECK_DRIFT, puff.strength);
      // The first tick takes it all the way along, out of the machine.
      const math::Vector3 along = puff.age == 1 ? step : CARRIED * step;
      puff.place =
          puff.place + along +
          ToWorld(math::VectorOf(math::Sin(AnyAngle(random)) * drift, rise,
                                 math::Cos(AnyAngle(random)) * drift),
                  machine.orientation);
    }
  }

  const std::vector<Particle>& DamageSmoke::Puffs() const {
    return puffs;
  }

}  // namespace ace::game
