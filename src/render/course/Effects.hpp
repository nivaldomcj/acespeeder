#pragma once

#include "render/gpu/Scene.hpp"
#include "render/models/EffectModel.hpp"
#include "render/models/ModelCache.hpp"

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

  // Where a machine's model stands, as large as in a race.
  Placement MachineAt(Placement placement);

  // Adds a machine (number 1 to 8) with its flame, which is as large as the
  // machine pushes hard: 1 is its best. Its shadows are the course's
  // (DrawnCourse::AddShadow). The placement's scale is not used. The fog is
  // for all of it. skyOver: how much of the sky there is over it, from 0 to 1,
  // for its paint to mirror where the scene has surroundings. flameReach: how
  // many times as long as the original's its flame is.
  void AddMachine(std::vector<SceneItem>& items, ModelCache& models, int number,
                  const Placement& placement, float push, float ticks,
                  const std::optional<Fog>& fog = std::nullopt,
                  float skyOver = 1.0f, float flameReach = 1.0f);

}  // namespace ace::render
