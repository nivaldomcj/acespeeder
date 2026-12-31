#include "render/models/ParticleCloud.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace ace::render {

  namespace {

    constexpr std::array<Vertex, 6> SQUARE{
        Vertex{.position = {.x = -1.0f, .y = 1.0f}},
        Vertex{.position = {.x = 1.0f, .y = 1.0f}, .u = 1.0f},
        Vertex{.position = {.x = 1.0f, .y = -1.0f}, .u = 1.0f, .v = 1.0f},
        Vertex{.position = {.x = -1.0f, .y = 1.0f}},
        Vertex{.position = {.x = 1.0f, .y = -1.0f}, .u = 1.0f, .v = 1.0f},
        Vertex{.position = {.x = -1.0f, .y = -1.0f}, .v = 1.0f},
    };

    // The size of a wreck's puff, and how much it grows.
    constexpr float WRECK_SMALLEST = 5.0f;
    constexpr float WRECK_GROWTH = 50.0f;

    // How old a particle is between two ticks, from 0 to 1.
    float AgeOf(const game::Particle& particle, float part, int life) {
      const float ticks =
          std::max(static_cast<float>(particle.age - 1) + part, 0.0f);
      return std::min(ticks / static_cast<float>(life), 1.0f);
    }

    // From grey to blue while it goes out.
    SceneItem PuffOf(const Mesh& square, const Texture* picture,
                     const math::Vector3& place,
                     const math::Orientation& camera, float age, float size,
                     float strength) {
      const float left = 1.0f - age;
      const float bright = strength * 180.0f / 255.0f;
      const float grey = left * left * bright;
      return {
          .mesh = &square,
          .texture = picture,
          .placement =
              {
                  .position = place,
                  .orientation = camera,
                  .scale = {.x = size, .y = size, .z = 1.0f},
              },
          .look =
              {
                  .blend = Blend::ADD,
                  .tint = {.red = grey, .green = grey, .blue = left * bright},
              },
      };
    }

  }  // namespace

  ParticleCloud::ParticleCloud(const Gpu& gpu) : square(gpu, SQUARE) {}

  void ParticleCloud::Add(std::vector<SceneItem>& items, TextureCache& textures,
                          const game::Sparks& sparks, const math::Pose& machine,
                          const math::Orientation& camera, float part) const {
    const Texture* const picture = textures.Find("fire.bmp");
    for (const game::Particle& spark : sparks.Flying()) {
      const float age = AgeOf(spark, part, game::Sparks::LIFE);
      const float heat = 1.0f - age * age * age;
      // From orange to a dark red.
      const float yellow = ((1.0f - age) * 35.0f + 15.0f) / 255.0f * heat;
      items.push_back({
          .mesh = &square,
          .texture = picture,
          .placement =
              {
                  .position = machine.position +
                              ToWorld(spark.At(part), machine.orientation),
                  .orientation = camera,
                  .scale = {.x = 0.5f, .y = 1.0f, .z = 1.0f},
              },
          .look =
              {
                  .blend = Blend::ADD,
                  .tint =
                      {
                          .red = heat,
                          .green = 4.0f * yellow,
                          .blue = yellow,
                      },
              },
      });
    }
  }

  void ParticleCloud::Add(std::vector<SceneItem>& items, TextureCache& textures,
                          const game::Smoke& smoke, const math::Vector3& away,
                          const math::Orientation& camera, float part) const {
    const Texture* const picture = textures.Find("smoke.bmp");
    for (const game::Particle& puff : smoke.Puffs()) {
      const float age = AgeOf(puff, part, game::Smoke::LIFE);
      items.push_back(PuffOf(square, picture, puff.At(part) + away, camera, age,
                             age * WRECK_GROWTH + WRECK_SMALLEST, 1.0f));
    }
  }

  void ParticleCloud::Add(std::vector<SceneItem>& items, TextureCache& textures,
                          const game::DamageSmoke& smoke,
                          const math::Vector3& away,
                          const math::Orientation& camera, float part) const {
    const Texture* const picture = textures.Find("smoke.bmp");
    for (const game::Particle& puff : smoke.Puffs()) {
      const float age = AgeOf(puff, part, game::DamageSmoke::LIFE);
      // From a thin and small one, through which the player sees the road, to
      // a wreck's.
      const float size =
          age * std::lerp(16.0f, WRECK_GROWTH, puff.strength) + WRECK_SMALLEST;
      items.push_back(PuffOf(square, picture, puff.At(part) + away, camera, age,
                             size, std::lerp(0.35f, 1.0f, puff.strength)));
    }
  }

}  // namespace ace::render
