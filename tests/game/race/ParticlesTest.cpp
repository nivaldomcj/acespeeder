#include "game/race/Particles.hpp"

#include <catch2/catch_test_macros.hpp>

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
