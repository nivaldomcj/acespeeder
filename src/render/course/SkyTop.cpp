#include "render/course/SkyTop.hpp"

#include <algorithm>

namespace ace::render {

  DividedSky DivideSky(const assets::Model& sky) {
    // Of the model's own size, whose radius is 1. The upper walls stand on
    // corners that are a little higher.
    constexpr float ABOVE = 0.4f;
    // How far the picture reaches from its middle to its edges.
    constexpr float REACH = 0.9f;
    DividedSky divided;
    for (const assets::ModelTriangle& triangle : sky.triangles) {
      const bool isAbove = std::ranges::all_of(
          triangle.corners, [](const assets::ModelCorner& corner) {
            return corner.position.y > ABOVE;
          });
      for (const assets::ModelCorner& corner : triangle.corners) {
        // A model counts v from the bottom row of its texture.
        Vertex vertex{
            .position = corner.position,
            .normal = corner.normal,
            .u = corner.u,
            .v = 1.0f - corner.v,
            .color = sky.materials.at(triangle.material).color,
        };
        if (isAbove) {
          vertex.u = 0.5f + corner.position.x / (2.0f * REACH);
          vertex.v = 0.5f + corner.position.z / (2.0f * REACH);
        }
        (isAbove ? divided.above : divided.around).push_back(vertex);
      }
    }
    return divided;
  }

}  // namespace ace::render
