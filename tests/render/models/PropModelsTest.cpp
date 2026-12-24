#include "render/MadeData.hpp"
#include "render/TestGpu.hpp"
#include "render/models/PropModels.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

using ace::game::Doors;
using ace::game::PropKind;
using ace::render::AddClosedProp;
using ace::render::AddDoors;
using ace::render::AddProp;
using ace::render::Fog;
using ace::render::ModelCache;
using ace::render::SceneItem;
using ace::tests::MadeData;
using ace::tests::TestGpu;
using Catch::Approx;

TEST_CASE("a model stands where it is put, in the screen's size and colors") {
  const TestGpu gpu;
  const MadeData data({"box.x", "board2.x", "machine4.x", "title.x"});
  ModelCache models(gpu.Get(), data.Path());
  std::vector<SceneItem> items;
  const ace::math::Vector3 place{.x = 1.0f, .y = 2.0f, .z = 3.0f};
  AddProp(items, models,
          {.kind = PropKind::MODE_BOX, .pose = {.position = place}});
  REQUIRE(items.size() == 1);
  CHECK(items.at(0).placement.position == place);
  CHECK(items.at(0).placement.scale.x == 10.5f);
  // Racing's is red.
  CHECK(items.at(0).look.tint.red == 1.0f);
  CHECK(items.at(0).look.tint.green == Approx(0.3f));
  CHECK(items.at(0).look.tint.blue == Approx(0.3f));

  // A stage's board and a course's are the same model in other colors.
  AddProp(items, models, {.kind = PropKind::STAGE_BOARD, .number = 1});
  AddProp(items, models, {.kind = PropKind::COURSE_BOARD, .number = 1});
  REQUIRE(items.size() == 3);
  CHECK(items.at(1).mesh == items.at(2).mesh);
  CHECK(items.at(1).look.tint.green == Approx(0.5f));
  CHECK(items.at(2).look.tint.blue == Approx(0.5f));

  // The menu's machines are smaller than a race's, and brighter.
  AddProp(items, models, {.kind = PropKind::MACHINE, .number = 3},
          Fog{.end = 5000.0f});
  REQUIRE(items.size() == 4);
  CHECK(items.at(3).placement.scale.x == 16.0f);
  CHECK(items.at(3).look.gloss.power == 2.0f);
  CHECK(items.at(3).look.fog.has_value());

  // The sign over the start line is the title, larger.
  AddProp(items, models, {.kind = PropKind::TITLE});
  AddProp(items, models, {.kind = PropKind::START_SIGN});
  REQUIRE(items.size() == 6);
  CHECK(items.at(4).mesh == items.at(5).mesh);
  CHECK(items.at(5).placement.scale.x > items.at(4).placement.scale.x);
}

TEST_CASE("the remix's stages have the first boards again, in blue") {
  const TestGpu gpu;
  const MadeData data({"board1.x", "board3.x"});
  ModelCache models(gpu.Get(), data.Path());
  std::vector<SceneItem> items;
  for (const int stage : {0, 6, 2, 8}) {
    AddProp(items, models, {.kind = PropKind::STAGE_BOARD, .number = stage});
  }
  REQUIRE(items.size() == 4);
  CHECK(items.at(0).mesh == items.at(1).mesh);
  CHECK(items.at(2).mesh == items.at(3).mesh);
  CHECK(items.at(0).look.tint.red == 1.0f);
  CHECK(items.at(0).look.tint.blue == Approx(0.3f));
  for (const std::size_t remix : {1U, 3U}) {
    CHECK(items.at(remix).look.tint.red == Approx(0.3f));
    CHECK(items.at(remix).look.tint.blue == 1.0f);
  }
}

TEST_CASE("a machine or a stage that isn't open is dark grey") {
  const TestGpu gpu;
  const MadeData data({"board2.x", "machine6.x"});
  ModelCache models(gpu.Get(), data.Path());
  for (const PropKind kind : {PropKind::STAGE_BOARD, PropKind::MACHINE}) {
    const ace::game::Prop prop{
        .kind = kind,
        .number = kind == PropKind::MACHINE ? 5 : 1,
        .pose = {.position = {.x = 4.0f}},
    };
    std::vector<SceneItem> items;
    AddProp(items, models, prop);
    AddClosedProp(items, models, prop);
    REQUIRE(items.size() == 2);
    const SceneItem& open = items.front();
    const SceneItem& closed = items.back();
    // The same thing in the same place, from the model in greys.
    CHECK(closed.placement.position == open.placement.position);
    CHECK(closed.placement.scale == open.placement.scale);
    CHECK(closed.mesh != open.mesh);
    const auto isGrey = [](const ace::render::Color& color) {
      return color.red == color.green && color.green == color.blue;
    };
    CHECK(isGrey(closed.look.tint));
    CHECK(closed.look.tint.red < 0.5f);
    CHECK(isGrey(closed.look.gloss.emissive));
    CHECK(isGrey(closed.look.gloss.specular));
    CHECK(closed.look.gloss.emissive.red < 0.2f);
  }
}

TEST_CASE("the doors are drawn while they are shown") {
  const TestGpu gpu;
  const MadeData data({"doora.x", "doorb.x"});
  ModelCache models(gpu.Get(), data.Path());
  std::vector<SceneItem> items;
  Doors doors;
  doors.Open(110.0);
  AddDoors(items, models, doors, 1.0f, {});
  CHECK(items.empty());
  doors.Open(40.0);
  AddDoors(items, models, doors, 1.0f, {});
  REQUIRE(items.size() == 2);
  CHECK(items.at(0).placement.position.y > 0.0f);
  CHECK(items.at(1).placement.position.y < 0.0f);
}

TEST_CASE("the doors of a wide picture go on to its sides") {
  const TestGpu gpu;
  const MadeData data({"doora.x", "doorb.x"});
  ModelCache models(gpu.Get(), data.Path());
  const Doors doors;
  constexpr ace::math::Pose CAMERA{.position = {.x = 10.0f}};
  // How far to the left and right of the camera the upper halves reach at
  // their distance, each 120 units wide.
  const auto reach = [&](float aspect) {
    std::vector<SceneItem> items;
    AddDoors(items, models, doors, 1.0f, CAMERA, aspect);
    float left = 0.0f;
    float right = 0.0f;
    for (const SceneItem& item : items) {
      const ace::math::Vector3& place = item.placement.position;
      CHECK(place.z == items.front().placement.position.z);
      if (item.mesh == items.front().mesh) {
        left = std::min(left, place.x - CAMERA.position.x - 60.0f);
        right = std::max(right, place.x - CAMERA.position.x + 60.0f);
      }
    }
    return std::array{left, right, static_cast<float>(items.size())};
  };
  CHECK(reach(4.0f / 3.0f) == std::array{-60.0f, 60.0f, 2.0f});
  // 63 units ahead, where their deepest parts are, a picture shows 47.25 up
  // and as many times that to the side as it is wider than high.
  constexpr std::array REACHES{
      std::array{16.0f / 9.0f, 180.0f}, std::array{2.4f, 180.0f},
      std::array{32.0f / 9.0f, 180.0f}, std::array{6.25f, 300.0f},
      std::array{20.0f, 1020.0f},
  };
  for (const auto& [aspect, far] : REACHES) {
    CHECK(far >= 47.25f * aspect);
    // As many more on each side of both halves, without a gap.
    CHECK(reach(aspect) == std::array{-far, far, far / 60.0f * 2.0f});
  }
}
