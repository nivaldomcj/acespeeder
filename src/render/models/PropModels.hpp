#pragma once

#include "game/screens/Doors.hpp"
#include "game/screens/Props.hpp"
#include "math/space/Pose.hpp"
#include "render/gpu/Scene.hpp"
#include "render/models/ModelCache.hpp"

#include <optional>
#include <vector>

namespace ace::render {

  // Adds one of the models that the menu, the opening, the course demo and
  // the closing are made of. Original: the sizes and colors are in 0x422d30,
  // 0x41a7f0, 0x417090 and 0x40f190.
  void AddProp(std::vector<SceneItem>& items, ModelCache& models,
               const game::Prop& prop,
               const std::optional<Fog>& fog = std::nullopt);

  // Adds one that the player can't pick yet: in dark greys, whatever its own
  // colors are. The original shows them like the others.
  void AddClosedProp(std::vector<SceneItem>& items, ModelCache& models,
                     const game::Prop& prop);

  // Adds both halves of the doors, if they are shown, in front of the camera
  // and part of the way (0 to 1) to the last tick. In a picture wider than
  // the original's more of the same stands on both sides. Original: 0x40db90.
  void AddDoors(std::vector<SceneItem>& items, ModelCache& models,
                const game::Doors& doors, float part, const math::Pose& camera,
                float aspect = SCREEN_ASPECT);

}  // namespace ace::render
