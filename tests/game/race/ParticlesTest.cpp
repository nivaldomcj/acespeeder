#include "game/race/Particles.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cmath>

using ace::game::DamageAt;
using ace::game::DamageSmoke;
using ace::game::Particle;
using ace::game::Random;
using ace::game::Smoke;
using ace::game::Sparks;
using ace::math::Vector3;

TEST_CASE("sparks fly up and away, fall, and go out") {
  Random random(1);
  Sparks sparks;
  const Vector3 from{.x = 20.0f, .y = 10.0f};
  sparks.Throw(from, 4, random);
  REQUIRE(sparks.Flying().size() == 4);
  CHECK(sparks.Flying().front().At(0.5f) == from);
  sparks.Advance();
  for (const Particle& spark : sparks.Flying()) {
    CHECK(spark.place.y > from.y);
    // Halfway between two ticks it is halfway.
    CHECK(Length(spark.At(0.5f) - from) < Length(spark.At(1.0f) - from));
    CHECK(spark.At(0.0f) == from);
  }
  CHECK(sparks.Flying().at(0).place != sparks.Flying().at(1).place);
  for (int tick = 1; tick < Sparks::LIFE; ++tick) {
    sparks.Advance();
  }
  REQUIRE(sparks.Flying().size() == 4);
  // On their way down.
  CHECK(sparks.Flying().front().velocity.y < 0.0f);
  sparks.Advance();
  CHECK(sparks.Flying().empty());
}

TEST_CASE("there are never more than 50 sparks, the newest ones") {
  Random random(1);
  Sparks sparks;
  sparks.Throw({.x = 1.0f}, 30, random);
  sparks.Throw({.x = 2.0f}, 40, random);
  REQUIRE(sparks.Flying().size() == 50);
  CHECK(sparks.Flying().at(9).place.x == 1.0f);
  CHECK(sparks.Flying().at(10).place.x == 2.0f);
}

TEST_CASE("smoke rises from around its place") {
  Random random(1);
  Smoke smoke;
  const Vector3 place{.x = 100.0f, .y = 50.0f, .z = 7.0f};
  for (int tick = 0; tick < 60; ++tick) {
    smoke.Puff(place);
    smoke.Advance(random);
  }
  CHECK(smoke.Puffs().size() == Smoke::LIFE);
  for (const Particle& puff : smoke.Puffs()) {
    CHECK(puff.place.y == place.y + static_cast<float>(puff.age) * 5.0f);
    const Vector3 away = puff.place - place;
    CHECK(Length(Vector3{.x = away.x, .z = away.z}) <=
          10.01f + 2.83f * static_cast<float>(puff.age));
  }
  for (int tick = 0; tick <= Smoke::LIFE; ++tick) {
    smoke.Advance(random);
  }
  CHECK(smoke.Puffs().empty());
}

TEST_CASE("a machine looks the more broken the less power it has") {
  CHECK(DamageAt(100.0f) == 0.0f);
  CHECK(DamageAt(90.0f) == 0.0f);
  CHECK(DamageAt(89.0f) > 0.0f);
  float last = 0.0f;
  for (int power = 89; power >= 0; --power) {
    const float damage = DamageAt(static_cast<float>(power));
    CHECK(damage > last);
    last = damage;
  }
  CHECK(last == 1.0f);
  CHECK(DamageAt(-0.5f) == 1.0f);
}

TEST_CASE("a damaged machine smokes more often and more strongly") {
  const auto smokeOf = [](float damage) {
    Random random(1);
    DamageSmoke smoke;
    for (int tick = 0; tick < 100; ++tick) {
      smoke.Advance({}, damage, random);
    }
    return smoke;
  };
  CHECK(smokeOf(0.0f).Puffs().empty());
  const auto little = smokeOf(0.1f).Puffs();
  const auto half = smokeOf(0.5f).Puffs();
  const auto most = smokeOf(1.0f).Puffs();
  REQUIRE(!little.empty());
  CHECK(little.size() < half.size());
  CHECK(half.size() < most.size());
  // One in every tick, as over a wreck.
  CHECK(most.size() == DamageSmoke::LIFE);
  CHECK(little.front().strength < half.front().strength);
  CHECK(half.front().strength < most.front().strength);
}

TEST_CASE("without any power left a machine smokes as a wreck does") {
  const Vector3 place{.x = 100.0f, .y = 50.0f, .z = 7.0f};
  Random random(1);
  Random same(1);
  Smoke wreck;
  DamageSmoke smoke;
  for (int tick = 0; tick < 60; ++tick) {
    wreck.Puff(place);
    wreck.Advance(random);
    smoke.Advance({.position = place}, DamageAt(0.0f), same);
  }
  REQUIRE(smoke.Puffs().size() == wreck.Puffs().size());
  for (std::size_t puff = 0; puff < wreck.Puffs().size(); ++puff) {
    CHECK(Length(smoke.Puffs().at(puff).place - wreck.Puffs().at(puff).place) <
          0.01f);
    CHECK(smoke.Puffs().at(puff).strength == wreck.Puffs().at(puff).strength);
  }
}

TEST_CASE("a machine's smoke goes along with it and falls behind slowly") {
  // As fast as a machine gets, in units a tick.
  constexpr float SPEED = 41.0f;
  Random random(1);
  DamageSmoke smoke;
  ace::math::Pose machine;
  for (int tick = 0; tick < 100; ++tick) {
    machine.position.z += SPEED;
    smoke.Advance(machine, 1.0f, random);
    // A new one is around the machine between the ticks too, not where that
    // will be only after them.
    const float from =
        tick == 0 ? machine.position.z : machine.position.z - SPEED;
    CHECK(std::abs(smoke.Puffs().back().before.z - from) < 10.1f);
  }
  for (const Particle& puff : smoke.Puffs()) {
    const float behind = machine.position.z - puff.place.z;
    CHECK(behind > -20.0f);
    // The nearest camera is 75 away.
    CHECK(behind < 60.0f);
    CHECK(puff.place.y > 0.0f);
  }
  // Repaired, it lets out no more.
  for (int tick = 0; tick <= DamageSmoke::LIFE; ++tick) {
    smoke.Advance(machine, 0.0f, random);
  }
  CHECK(smoke.Puffs().empty());
}
