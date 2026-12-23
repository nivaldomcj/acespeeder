#include "render/gpu/Scene.hpp"

#include <cmath>

namespace ace::render {

  bool IsInSight(const Ball& ball, const Camera& camera, float aspect) {
    const math::Vector3 there =
        ToLocal(ball.middle - camera.position, camera.orientation);
    if (there.z + ball.radius < camera.near ||
        there.z - ball.radius > camera.far) {
      return false;
    }
    // Beyond one of the four sides, which go out from the camera and get so
    // much wider with each unit ahead.
    const auto isBeyond = [&](float beside, float wider) {
      return std::abs(beside) - wider * there.z >
             ball.radius * std::sqrt(1.0f + wider * wider);
    };
    return !isBeyond(there.y, camera.halfHeight) &&
           !isBeyond(there.x, camera.halfHeight * aspect);
  }

}  // namespace ace::render
