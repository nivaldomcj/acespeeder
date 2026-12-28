#include "render/MadeData.hpp"
#include "render/TestGpu.hpp"
#include "render/models/ModelCache.hpp"
#include "viewer/views/DrawnCount.hpp"

#include <catch2/catch_test_macros.hpp>

using ace::viewer::CountOf;
using ace::viewer::DrawnCount;

TEST_CASE("a scene's meshes and corners are counted, each time it has them") {
  const ace::tests::TestGpu gpu;
  // One triangle, and one of two.
  const ace::tests::MadeData data({"box.x", "sky1.x"});
  ace::assets::WriteFile(data.Path() / "models" / "sky1.x",
                         ace::tests::SkyOfTwo());
  ace::render::ModelCache models(gpu.Get(), data.Path());
  ace::render::Scene scene;
  CHECK(CountOf(scene) == DrawnCount{});
  models.Get("box.x").AddTo(scene.items, {});
  CHECK(CountOf(scene) == DrawnCount{.meshes = 1, .corners = 3});
  models.Get("sky1.x").AddTo(scene.items, {});
  models.Get("box.x").AddTo(scene.items, {});
  CHECK(CountOf(scene) == DrawnCount{.meshes = 3, .corners = 12});
}
