#include "MadeData.hpp"
#include "TestGpu.hpp"
#include "render/PropModels.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <vector>

using ace::game::Doors;
using ace::game::PropKind;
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
