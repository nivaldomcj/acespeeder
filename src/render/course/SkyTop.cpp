#include "render/course/SkyTop.hpp"

#include <algorithm>
#include <span>

namespace ace::render {

  std::vector<Vertex> WholeSky(const assets::Model& sky) {
    std::vector<Vertex> corners;
    for (const assets::ModelTriangle& triangle : sky.triangles) {
      for (const assets::ModelCorner& corner : triangle.corners) {
        // A model counts v from the bottom row of its texture.
        corners.push_back({
            .position = corner.position,
            .normal = corner.normal,
            .u = corner.u,
            .v = 1.0f - corner.v,
            .color = sky.materials.at(triangle.material).color,
        });
      }
    }
    return corners;
  }

  DividedSky DivideSky(const assets::Model& sky) {
    // Of the model's own size, whose radius is 1. The upper walls stand on
    // corners that are a little higher.
    constexpr float ABOVE = 0.4f;
    // How far the picture reaches from its middle to its edges.
    constexpr float REACH = 0.9f;
    DividedSky divided;
    std::vector<Vertex> corners = WholeSky(sky);
    for (std::span<Vertex> rest(corners); !rest.empty();
         rest = rest.subspan(3)) {
      const auto triangle = rest.first(3);
      const bool isAbove = std::ranges::all_of(
          triangle,
          [](const Vertex& corner) { return corner.position.y > ABOVE; });
      for (Vertex& corner : triangle) {
        if (isAbove) {
          corner.u = 0.5f + corner.position.x / (2.0f * REACH);
          corner.v = 0.5f + corner.position.z / (2.0f * REACH);
        }
        (isAbove ? divided.above : divided.around).push_back(corner);
      }
    }
    return divided;
  }

}  // namespace ace::render
