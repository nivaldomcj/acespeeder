#pragma once

#include "render/EffectModel.hpp"
#include "render/ModelCache.hpp"
#include "render/Scene.hpp"

#include <optional>
#include <vector>

namespace ace::render {

  // What an effect looks like at one moment: how its model is stretched and
  // moved, in the model's own directions, and how it is drawn.
  struct EffectFrame {
    math::Vector3 scale;
    math::Vector3 move;
    Look look;
  };

  // ticks is how long the screen has been running.
  EffectFrame FrameOf(Effect effect, float progress, float ticks);

  // Adds an effect to a scene. placement says where its frame stands and
  // which way it faces; its scale is not used.
  void AddEffect(std::vector<SceneItem>& items, ModelCache& models,
                 Effect effect, const Placement& placement, float progress,
                 float ticks, const std::optional<Fog>& fog = std::nullopt);

  // Adds a machine (number 1 to 8) with its shadow and its flame, which is
  // as large as the machine pushes hard (0 to 1).
  void AddMachine(std::vector<SceneItem>& items, ModelCache& models, int number,
                  const Placement& placement, float push, float ticks);

}  // namespace ace::render
