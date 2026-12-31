#include "PlayerFiles.hpp"
#include "game/base/Random.hpp"
#include "game/race/Particles.hpp"
#include "render/TestGpu.hpp"
#include "render/models/DrawnModel.hpp"
#include "render/models/ParticleCloud.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <vector>

using ace::game::DamageSmoke;
using ace::game::Random;
using ace::game::Smoke;
using ace::render::Blend;
using ace::render::ParticleCloud;
using ace::render::SceneItem;
using ace::render::TextureCache;
using ace::tests::TemporaryFolder;
using ace::tests::TestGpu;
using Catch::Matchers::WithinAbs;

namespace {

  constexpr float BRIGHT = 180.0f / 255.0f;

  // How a smoke's oldest puff is drawn.
  SceneItem Drawn(const TestGpu& gpu, const auto& smoke) {
    const TemporaryFolder folder("smoke");
    TextureCache textures(gpu.Get(), folder.Path());
    const ParticleCloud cloud(gpu.Get());
    std::vector<SceneItem> items;
    cloud.Add(items, textures, smoke, {}, {}, 1.0f);
    REQUIRE(items.size() == smoke.Puffs().size());
    return items.front();
  }

  // Half through the life of its first puff.
  SceneItem DrawnWith(const TestGpu& gpu, float damage) {
    Random random(1);
    DamageSmoke smoke;
    while (smoke.Puffs().empty() ||
           smoke.Puffs().front().age < DamageSmoke::LIFE / 2) {
      smoke.Advance({}, damage, random);
    }
    return Drawn(gpu, smoke);
  }

  void CheckWreck(const SceneItem& puff) {
    CHECK(puff.look.blend == Blend::ADD);
    CHECK_THAT(puff.placement.scale.x, WithinAbs(30.0, 1.0e-4));
    CHECK_THAT(puff.placement.scale.y, WithinAbs(30.0, 1.0e-4));
    CHECK_THAT(puff.look.tint.red, WithinAbs(0.25f * BRIGHT, 1.0e-4));
    CHECK_THAT(puff.look.tint.green, WithinAbs(0.25f * BRIGHT, 1.0e-4));
    CHECK_THAT(puff.look.tint.blue, WithinAbs(0.5f * BRIGHT, 1.0e-4));
  }

}  // namespace

TEST_CASE("a wreck's puff grows and goes out from grey to blue") {
  const TestGpu gpu;
  Random random(1);
  Smoke smoke;
  smoke.Puff({});
  for (int tick = 0; tick < Smoke::LIFE / 2; ++tick) {
    smoke.Advance(random);
  }
  CheckWreck(Drawn(gpu, smoke));
}

TEST_CASE("a damaged machine's puffs get larger and brighter to a wreck's") {
  const TestGpu gpu;
  CheckWreck(DrawnWith(gpu, 1.0f));
  float size = 0.0f;
  float light = 0.0f;
  for (const float damage : {0.1f, 0.4f, 0.7f, 1.0f}) {
    const SceneItem puff = DrawnWith(gpu, damage);
    CHECK(puff.placement.scale.x > size);
    CHECK(puff.look.tint.blue > light);
    size = puff.placement.scale.x;
    light = puff.look.tint.blue;
  }
}
