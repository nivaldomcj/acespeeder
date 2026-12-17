#include "PlayerFiles.hpp"
#include "TestGpu.hpp"
#include "assets/Files.hpp"
#include "game/MadeCourse.hpp"
#include "render/DrawnCourse.hpp"
#include "render/Effects.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using ace::game::Course;
using ace::math::Vector3;
using ace::render::Blend;
using ace::render::DrawnCourse;
using ace::render::ModelCache;
using ace::render::Scene;
using ace::render::SceneItem;
using ace::tests::TemporaryFolder;
using ace::tests::TestGpu;

namespace {

  constexpr std::string_view TRIANGLE = R"(xof 0302txt 0032
Mesh {
 3;
 0.0;0.0;0.0;,
 0.0;1.0;0.0;,
 1.0;1.0;0.0;;
 1;
 3;0,1,2;;
 MeshNormals {
  1;
  0.0;0.0;-1.0;;
  1;
  3;0,0,0;;
 }
 MeshTextureCoords {
  3;
  0.0;0.0;,
  0.0;1.0;,
  1.0;1.0;;
 }
 MeshMaterialList {
  1;
  1;
  0;;
  Material {
   1.0;1.0;1.0;1.0;;
   1.0;
   0.0;0.0;0.0;;
   0.0;0.0;0.0;;
  }
 }
}
)";

  // A data folder with a made-up triangle for every model asked for.
  class MadeData {
  public:
    explicit MadeData(const std::vector<std::string>& models) {
      std::filesystem::create_directories(folder.Path() / "models");
      std::filesystem::create_directories(folder.Path() / "textures");
      for (const std::string& model : models) {
        ace::assets::WriteFile(folder.Path() / "models" / model, TRIANGLE);
      }
    }

    [[nodiscard]] const std::filesystem::path& Path() const {
      return folder.Path();
    }

  private:
    TemporaryFolder folder{"course"};
  };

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

TEST_CASE("a machine has its shadow under it and its flame behind it") {
  const TestGpu gpu;
  const MadeData data({"shadow3.x", "machine3.x", "backfire.x"});
  ModelCache models(gpu.Get(), data.Path());
  std::vector<SceneItem> items;
  AddMachine(items, models, 3, {.position = {.y = 50.0f}}, 1.0f, 0.0f);
  REQUIRE(items.size() == 3);
  CHECK(items.at(0).placement.position == Vector3{.y = 48.0f});
  CHECK(items.at(0).look.tint == ace::render::Color{});
  CHECK(items.at(1).placement.position == Vector3{.y = 50.0f});
  CHECK(items.at(1).placement.scale ==
        Vector3{.x = 18.0f, .y = 18.0f, .z = 18.0f});
  CHECK(items.at(2).placement.position == Vector3{.y = 58.0f, .z = -18.0f});
  CHECK(items.at(2).look.blend == Blend::ADD);
}
