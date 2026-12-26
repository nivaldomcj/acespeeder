#include "game/MadeCourse.hpp"
#include "render/MadeData.hpp"
#include "render/TestGpu.hpp"
#include "render/course/DrawnCourse.hpp"
#include "render/course/Effects.hpp"
#include "render/course/SkyShadows.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

using ace::game::Course;
using ace::game::Detail;
using ace::game::Shadows;
using ace::math::Vector3;
using ace::render::DrawnCourse;
using ace::render::Light;
using ace::render::ModelCache;
using ace::render::Placement;
using ace::render::Scene;
using ace::render::SceneItem;
using ace::render::ShadowsUnder;
using ace::render::ThrownShadows;
using ace::tests::MadeData;
using ace::tests::TestGpu;
using Catch::Matchers::WithinAbs;

namespace {

  // Two buildings, a gate, and a tunnel for the third of its four pieces.
  Course Ring() {
    Course ring = ace::tests::RingCourse();
    for (ace::game::CourseSegment& segment : ring.segments) {
      segment.surfaces.at(3) = 9;
    }
    ring.segments.at(2).kind = ace::game::RoadKind::TUNNEL;
    ring.gates = {
        {.position = 1.0f, .scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f}},
    };
    ring.buildings = {
        {
            .position = 1.0f,
            .sideways = 900.0f,
            .scale = {.x = 100.0f, .y = 700.0f, .z = 100.0f},
        },
        {
            .position = 2.5f,
            .sideways = -900.0f,
            .scale = {.x = 50.0f, .y = 90.0f, .z = 50.0f},
        },
    };
    return ring;
  }

  MadeData Models() {
    return MadeData({
        "sky1.x",
        "ground1.x",
        "title.x",
        "titbar.x",
        "gate1.x",
        "build1.x",
        "shadow1.x",
        "machine1.x",
        "backfire.x",
    });
  }

  // None is as good as one without casters.
  ThrownShadows ThrownIn(const Scene& scene) {
    return scene.shadows.value_or(ThrownShadows{});
  }

}  // namespace

TEST_CASE("the light that throws shadows stands half-way up or higher") {
  const float low = GENERATE(0.0f, 0.2f, 0.7f);
  const Vector3 way = Normalized(Vector3{.x = 0.6f, .y = -low, .z = -0.8f});
  const Vector3 thrown = ShadowsUnder({.direction = way}, false).direction;
  CHECK_THAT(thrown.y, WithinAbs(-std::sqrt(0.5f), 1e-4));
  // From the same side.
  CHECK_THAT(thrown.x / thrown.z, WithinAbs(-0.75, 1e-4));
  CHECK_THAT(Length(thrown), WithinAbs(1.0, 1e-4));
  // A higher one stays.
  const Vector3 high = Normalized(Vector3{.x = 0.3f, .y = -1.0f});
  CHECK(ShadowsUnder({.direction = high}, false).direction == high);
  CHECK(ShadowsUnder({.direction = {.y = -1.0f}}, false).direction ==
        Vector3{.y = -1.0f});
}

TEST_CASE("a shadow has a little of the sky's color") {
  const Light evening{.above = {.red = 1.2f, .green = 0.9f, .blue = 0.6f}};
  const auto left = ShadowsUnder(evening, true).left;
  CHECK(left.red > left.green);
  CHECK(left.green > left.blue);
  CHECK(left.red < 0.5f);
  CHECK(left.blue > 0.3f);
  // Under a black sky it is grey, and not nothing.
  const auto dark = ShadowsUnder({.above = {}}, true).left;
  CHECK(dark.red == dark.blue);
  CHECK(dark.red > 0.3f);
}

TEST_CASE("only those shadows are thrown that the player picked") {
  const TestGpu gpu;
  const MadeData data = Models();
  ModelCache models(gpu.Get(), data.Path());
  const auto sceneWith = [&](Shadows kind) {
    const DrawnCourse course(gpu.Get(), Ring(), models, {}, {},
                             {.shadows = kind});
    return course.MakeScene({}, {}, 0.0f);
  };
  const auto takers = [](const Scene& scene) {
    return std::ranges::count_if(scene.items, [](const SceneItem& item) {
      return item.look.shadowed > 0.0f;
    });
  };
  for (const Shadows kind : {Shadows::OFF, Shadows::LEGACY, Shadows::SOFT}) {
    const Scene scene = sceneWith(kind);
    CHECK(!scene.shadows.has_value());
    CHECK(takers(scene) == 0);
  }
  const Scene machines = sceneWith(Shadows::MACHINES);
  CHECK(machines.shadows.has_value());
  CHECK(ThrownIn(machines).casters.empty());
  // Three open pieces, the gate, two buildings and the ground: not the
  // tunnel, not the sky.
  CHECK(takers(machines) == 7);
  const Scene everything = sceneWith(Shadows::EVERYTHING);
  CHECK(takers(everything) == 7);
  // The sign, its bar and the gate, and all that stands still is one.
  CHECK(ThrownIn(everything).casters.size() == 4);
  CHECK(ThrownIn(everything).reach > ThrownIn(machines).reach);
}

TEST_CASE("the course throws the shadows of its road and its buildings") {
  const TestGpu gpu;
  const MadeData data = Models();
  ModelCache models(gpu.Get(), data.Path());
  const Course ring = Ring();
  const auto sceneWith = [&](const Detail& detail) {
    const DrawnCourse course(gpu.Get(), ring, models, {}, {}, detail);
    const Scene scene = course.MakeScene({}, {}, 0.0f);
    const ThrownShadows thrown = ThrownIn(scene);
    REQUIRE(!thrown.casters.empty());
    // Each corner of what is drawn is in it.
    const auto& all = thrown.casters.back().mesh->Bounds();
    for (const SceneItem& item : scene.items) {
      if (item.placement.scale == Vector3{.x = 1.0f, .y = 1.0f, .z = 1.0f} &&
          item.placement.position == Vector3{} && item.look.shadowed > 0.0f) {
        const auto& [low, high] = item.mesh->Bounds();
        CHECK(all.low.x <= low.x);
        CHECK(all.low.z <= low.z);
        CHECK(all.high.x >= high.x);
        CHECK(all.high.z >= high.z);
      }
    }
    return all.high.y - all.low.y;
  };
  const float withBuildings = sceneWith({.shadows = Shadows::EVERYTHING});
  // Those that aren't drawn throw none.
  const float without =
      sceneWith({.objects = false, .shadows = Shadows::EVERYTHING});
  CHECK(withBuildings > without + 300.0f);
}

TEST_CASE("a machine throws its shadow where there is a sky") {
  const TestGpu gpu;
  const MadeData data = Models();
  ModelCache models(gpu.Get(), data.Path());
  const auto casters = [&](Shadows kind, float skyOver, bool hasRoad = true) {
    const DrawnCourse course(gpu.Get(), Ring(), models, {}, {},
                             {.shadows = kind});
    Scene scene = course.MakeScene({}, {}, 0.0f);
    const std::size_t before = ThrownIn(scene).casters.size();
    const std::size_t items = scene.items.size();
    course.AddShadow(scene, models, 1, {.position = {.y = 40.0f}},
                     hasRoad ? std::optional(Placement{}) : std::nullopt,
                     skyOver);
    CHECK(scene.items.size() == items + (hasRoad ? 1 : 0));
    const ThrownShadows thrown = ThrownIn(scene);
    if (thrown.casters.size() == before) {
      return 0;
    }
    // As large as the machine, where that is.
    const Placement& placement = thrown.casters.back().placement;
    CHECK(placement.position == Vector3{.y = 40.0f});
    CHECK(placement.scale == Vector3{.x = 18.0f, .y = 18.0f, .z = 18.0f});
    return static_cast<int>(thrown.casters.size() - before);
  };
  for (const Shadows kind : {Shadows::MACHINES, Shadows::EVERYTHING}) {
    CHECK(casters(kind, 1.0f) == 1);
    CHECK(casters(kind, 0.2f) == 1);
    CHECK(casters(kind, 0.0f) == 0);
    // Also over a gap, on what is far below.
    CHECK(casters(kind, 1.0f, false) == 1);
  }
  CHECK(casters(Shadows::SOFT, 1.0f) == 0);
}

TEST_CASE("a machine's shadow ends at the road unless that throws its own") {
  const TestGpu gpu;
  const MadeData data = Models();
  ModelCache models(gpu.Get(), data.Path());
  const auto reach = [&](Shadows kind, float high, bool hasRoad = true) {
    const DrawnCourse course(gpu.Get(), Ring(), models, {}, {},
                             {.shadows = kind});
    Scene scene = course.MakeScene({}, {}, 0.0f);
    course.AddShadow(scene, models, 1, {.position = {.y = 18.0f + high}},
                     hasRoad
                         ? std::optional(Placement{.position = {.y = 18.0f}})
                         : std::nullopt,
                     1.0f);
    return ThrownIn(scene).casters.back().reach;
  };
  constexpr float EVERYWHERE = ace::render::Caster{}.reach;
  // To the road and a little farther, along a light half-way up.
  CHECK(reach(Shadows::MACHINES, 2.0f) > 20.0f * std::sqrt(2.0f) + 40.0f);
  CHECK(reach(Shadows::MACHINES, 2.0f) < 120.0f);
  CHECK(reach(Shadows::MACHINES, 100.0f) > 118.0f * std::sqrt(2.0f) + 40.0f);
  CHECK(reach(Shadows::MACHINES, 2.0f, false) == EVERYWHERE);
  CHECK(reach(Shadows::EVERYTHING, 2.0f) == EVERYWHERE);
}

TEST_CASE("a machine takes shadows itself, but none in a tunnel") {
  const TestGpu gpu;
  const MadeData data = Models();
  ModelCache models(gpu.Get(), data.Path());
  const auto shadowed = [&](float skyOver) {
    std::vector<SceneItem> items;
    AddMachine(items, models, 1, {}, 1.0f, 0.0f, std::nullopt, skyOver);
    CHECK(items.back().look.shadowed == 0.0f);
    return items.at(0).look.shadowed;
  };
  CHECK(shadowed(1.0f) > 0.5f);
  CHECK(shadowed(1.0f) < 1.0f);
  CHECK(shadowed(0.0f) == 0.0f);
}

TEST_CASE("shadows are thrown also without the sky's light or the sky") {
  const TestGpu gpu;
  const MadeData data = Models();
  ModelCache models(gpu.Get(), data.Path());
  for (const Detail& detail :
       {Detail{.skyLight = false}, Detail{.sky = false}, Detail{}}) {
    const DrawnCourse course(gpu.Get(), Ring(), models, {}, {}, detail);
    const Scene scene = course.MakeScene({}, {}, 0.0f);
    REQUIRE(scene.shadows.has_value());
    const Vector3 direction = ThrownIn(scene).direction;
    CHECK(direction.y < -0.7f);
    CHECK_THAT(Length(direction), WithinAbs(1.0, 1e-4));
    // But not over the open ground of the course demo.
    CHECK(!course.MakeOpenGround({}, {}).shadows.has_value());
  }
}
