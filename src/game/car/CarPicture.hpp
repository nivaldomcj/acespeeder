#pragma once

#include "math/space/Pose.hpp"

#include <optional>

namespace ace::game {

  // A car as one picture shows it.
  struct CarPicture {
    math::Pose machine;
    // Only while there is a road below it.
    std::optional<math::Pose> shadow;
    // How hard it pushes (Car::Push): its flame is as large.
    float push = 0.0f;
  };

}  // namespace ace::game
