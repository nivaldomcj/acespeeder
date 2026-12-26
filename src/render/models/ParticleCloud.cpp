#include "render/models/ParticleCloud.hpp"

#include <algorithm>
#include <array>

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

    // How old a particle is between two ticks, from 0 to 1.
    float AgeOf(const game::Particle& particle, float part, int life) {
      const float ticks =
          std::max(static_cast<float>(particle.age - 1) + part, 0.0f);
      return std::min(ticks / static_cast<float>(life), 1.0f);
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
    constexpr float BRIGHT = 180.0f / 255.0f;
    const Texture* const picture = textures.Find("smoke.bmp");
    for (const game::Particle& puff : smoke.Puffs()) {
      const float age = AgeOf(puff, part, game::Smoke::LIFE);
      const float left = 1.0f - age;
      const float size = age * 50.0f + 5.0f;
      const float grey = left * left * BRIGHT;
      items.push_back({
          .mesh = &square,
          .texture = picture,
          .placement =
              {
                  .position = puff.At(part) + away,
                  .orientation = camera,
                  .scale = {.x = size, .y = size, .z = 1.0f},
              },
          .look =
              {
                  .blend = Blend::ADD,
                  .tint = {.red = grey, .green = grey, .blue = left * BRIGHT},
              },
      });
    }
  }

}  // namespace ace::render
