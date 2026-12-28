#include "viewer/views/DrawnCount.hpp"

#include "render/gpu/Renderer.hpp"

namespace ace::viewer {

  DrawnCount CountOf(const render::Scene& scene) {
    DrawnCount count{.meshes = scene.items.size()};
    for (const render::SceneItem& item : scene.items) {
      count.corners += item.mesh->CornerCount();
    }
    return count;
  }

}  // namespace ace::viewer
