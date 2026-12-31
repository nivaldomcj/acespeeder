#pragma once

#include "game/race/Particles.hpp"
#include "math/space/Orientation.hpp"
#include "math/space/Pose.hpp"
#include "render/gpu/Renderer.hpp"
#include "render/gpu/Scene.hpp"
#include "render/models/ModelCache.hpp"

#include <vector>

namespace ace::render {

  // Draws sparks and smoke: small pictures that always face the camera and
  // add their light to what is behind them. The Gpu must outlive it.
  class ParticleCloud {
  public:
    explicit ParticleCloud(const Gpu& gpu);

    // Part of the way (0 to 1) from the last tick but one to the last.
    // machine: what the sparks fly along with. Original: 0x4114b0.
    void Add(std::vector<SceneItem>& items, TextureCache& textures,
             const game::Sparks& sparks, const math::Pose& machine,
             const math::Orientation& camera, float part) const;
    // away: how far from where the game has the smoke. Original: 0x41f9e0.
    void Add(std::vector<SceneItem>& items, TextureCache& textures,
             const game::Smoke& smoke, const math::Vector3& away,
             const math::Orientation& camera, float part) const;
    void Add(std::vector<SceneItem>& items, TextureCache& textures,
             const game::DamageSmoke& smoke, const math::Vector3& away,
             const math::Orientation& camera, float part) const;

  private:
    // Two units wide and high.
    Mesh square;
  };

}  // namespace ace::render
