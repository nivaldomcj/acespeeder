#include "game/MadeCourse.hpp"
#include "render/MadeData.hpp"
#include "render/TestGpu.hpp"
#include "render/course/DrawnCourse.hpp"
#include "render/course/Effects.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

using ace::game::Course;
using ace::math::Vector3;
using ace::render::Blend;
using ace::render::DrawnCourse;
using ace::render::ModelCache;
using ace::render::Placement;
using ace::render::Scene;
using ace::render::SceneItem;
using ace::tests::MadeData;
using ace::tests::TestGpu;

namespace {

  const std::vector<std::string>& CourseModels() {
    static const std::vector<std::string> NAMES{
        "sky1.x", "ground1.x", "title.x", "titbar.x", "build1.x", "search.x",
    };
    return NAMES;
  }

  // The ring with a floor in the middle of its road.
  Course PavedRing() {
    Course ring = ace::tests::RingCourse();
    for (ace::game::CourseSegment& segment : ring.segments) {
      segment.surfaces.at(3) = 9;
    }
    return ring;
  }

  std::ptrdiff_t CountAt(const Scene& scene, const Vector3& scale) {
    return std::ranges::count_if(scene.items, [&](const SceneItem& item) {
      return item.placement.scale == scale;
    });
  }

  constexpr Vector3 GROUND{.x = 32'000.0f, .y = 32'000.0f, .z = 32'000.0f};
  constexpr Vector3 SKY{.x = 16'200.0f, .y = 10'125.0f, .z = 16'200.0f};

}  // namespace

TEST_CASE("the sky and the ground go along with the viewer, without fog") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  const DrawnCourse course(gpu.Get(), PavedRing(), models);
  const Scene scene =
      course.MakeScene({.x = 8100.0f, .y = 300.0f, .z = -100.0f}, {}, 0.0f);
  REQUIRE(CountAt(scene, GROUND) == 1);
  REQUIRE(CountAt(scene, SKY) == 1);
  for (const SceneItem& item : scene.items) {
    if (item.placement.scale == GROUND) {
      // In steps of 8,000.
      CHECK(item.placement.position == Vector3{.x = 8000.0f, .z = -8000.0f});
      CHECK_FALSE(item.look.fog.has_value());
    }
    if (item.placement.scale == SKY) {
      CHECK(item.placement.position == Vector3{.x = 8100.0f, .z = -100.0f});
      CHECK_FALSE(item.look.fog.has_value());
    }
  }
}

TEST_CASE("what is far from the viewer is left out") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  Course ring = PavedRing();
  ring.buildings.push_back({.position = 0.5f});
  const DrawnCourse course(gpu.Get(), ring, models,
                           {{.position = 1.0f, .sideways = 2000.0f}});
  const auto count = [&](float x) {
    Scene scene = course.MakeScene({.x = x}, {}, 0.0f);
    const std::size_t before = scene.items.size();
    course.AddSearchlights(scene, 0.0f);
    return std::pair(before, scene.items.size() - before);
  };
  // Ground, sky, two parts of the sign, four road pieces and a building.
  CHECK(count(0.0f) == std::pair(std::size_t{9}, std::size_t{1}));
  // The ring is 1,000 units around the origin.
  CHECK(count(8000.0f) == std::pair(std::size_t{3}, std::size_t{1}));
  CHECK(count(20'000.0f) == std::pair(std::size_t{2}, std::size_t{0}));
}

TEST_CASE("the open ground is only that, and the sky") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  const DrawnCourse course(gpu.Get(), PavedRing(), models);
  const Scene scene = course.MakeOpenGround({.y = 50.0f}, {});
  CHECK(scene.items.size() == 2);
  CHECK(CountAt(scene, GROUND) == 1);
  CHECK(CountAt(scene, SKY) == 1);
}

TEST_CASE("the start sign can stand another way, but not its bar") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  const DrawnCourse course(gpu.Get(), PavedRing(), models);
  const ace::math::Pose turned{
      .position = {.x = 10.0f, .y = 20.0f},
      .orientation = ace::math::AroundY(1.0f),
  };
  const auto at = [&](const Scene& scene) {
    return std::ranges::count_if(scene.items, [&](const SceneItem& item) {
      return item.placement.position == turned.position &&
             item.placement.orientation == turned.orientation;
    });
  };
  const Scene usual = course.MakeScene({}, {}, 0.0f);
  const Scene other = course.MakeScene({}, {}, 0.0f, turned);
  CHECK(at(usual) == 0);
  CHECK(at(other) == 1);
  CHECK(other.items.size() == usual.items.size());
}

TEST_CASE("the course is fogged and the searchlights shine") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  const DrawnCourse course(gpu.Get(), PavedRing(), models,
                           {{.position = 1.0f, .sideways = 2000.0f}});
  Scene scene = course.MakeScene({}, {}, 0.0f);
  // The road comes last here, for there is no scenery.
  CHECK(scene.items.back().look.fog.has_value());
  course.AddSearchlights(scene, 0.0f);
  CHECK(scene.items.back().look.blend == Blend::ADD);
  CHECK(scene.items.back().placement.position.y == 0.0f);
}

TEST_CASE("a machine has its shadow below and its flame behind it") {
  const TestGpu gpu;
  const MadeData data({"shadow3.x", "machine3.x", "backfire.x"});
  ModelCache models(gpu.Get(), data.Path());
  std::vector<SceneItem> items;
  AddMachine(items, models, 3, {.position = {.y = 50.0f}},
             Placement{.position = {.y = 18.0f}}, 1.0f, 0.0f);
  REQUIRE(items.size() == 3);
  CHECK(items.at(0).placement.position == Vector3{.y = 18.0f});
  CHECK(items.at(0).look.tint == ace::render::Color{});
  CHECK(items.at(1).placement.position == Vector3{.y = 50.0f});
  CHECK(items.at(1).placement.scale ==
        Vector3{.x = 18.0f, .y = 18.0f, .z = 18.0f});
  CHECK(items.at(2).placement.position == Vector3{.y = 58.0f, .z = -18.0f});
  CHECK(items.at(2).look.blend == Blend::ADD);

  // Where there is no road below it, it has none.
  items.clear();
  AddMachine(items, models, 3, {}, std::nullopt, 1.0f, 0.0f);
  CHECK(items.size() == 2);
}

TEST_CASE("without the sky, the objects or the lights they are not drawn") {
  const TestGpu gpu;
  const MadeData data(CourseModels());
  ModelCache models(gpu.Get(), data.Path());
  Course ring = PavedRing();
  ring.buildings = {{.position = 1.0f}};
  const std::vector<ace::game::Searchlight> lights{{.position = 1.0f}};
  const auto draw = [&](const ace::game::Detail& detail) {
    const DrawnCourse course(gpu.Get(), ring, models, lights, {}, detail);
    Scene scene = course.MakeScene({}, {}, 0.0f);
    course.AddSearchlights(scene, 0.0f);
    return scene;
  };
  const Scene all = draw({});
  CHECK(CountAt(all, SKY) == 1);
  const Scene dark = draw({.sky = false});
  CHECK(CountAt(dark, SKY) == 0);
  CHECK(dark.background.blue > 0.0f);
  CHECK(dark.items.size() == all.items.size() - 1);
  CHECK(draw({.objects = false}).items.size() == all.items.size() - 1);
  CHECK(draw({.lights = false}).items.size() == all.items.size() - 1);
}
