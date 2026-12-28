#pragma once

#include "render/gpu/Scene.hpp"

#include <cstddef>

namespace ace::viewer {

  // How much a scene takes to draw.
  struct DrawnCount {
    std::size_t meshes = 0;
    std::size_t corners = 0;

    bool operator==(const DrawnCount&) const = default;
  };

  DrawnCount CountOf(const render::Scene& scene);

}  // namespace ace::viewer
