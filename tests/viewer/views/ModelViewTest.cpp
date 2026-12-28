#include "assets/files/DataError.hpp"
#include "assets/files/Files.hpp"
#include "render/MadeData.hpp"
#include "render/TestGpu.hpp"
#include "viewer/views/FoundControl.hpp"
#include "viewer/views/ModelView.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <string>
#include <vector>

using ace::tests::FindControl;
using ace::tests::FoundControl;
using ace::viewer::Choice;
using ace::viewer::Models;
using ace::viewer::ModelView;
using ace::viewer::ShownLook;
using ace::viewer::Slider;
using ace::viewer::Switch;
using Catch::Matchers::WithinAbs;

TEST_CASE("the viewer steps through the models in a circle") {
  const ace::tests::TestGpu gpu;
  const ace::tests::MadeData data({"ring.x", "box.x", "nn.x"});
  Models models(gpu.Get(), data.Path());
  ModelView view(models, {}, {}, "");
  CHECK(view.Subject() == "box.x");
  view.Step(-1);
  CHECK(view.Subject() == "ring.x");
  view.Step(1);
  CHECK(view.Subject() == "box.x");
  CHECK_THROWS_AS(ModelView(models, {}, {}, "none.x"), ace::assets::DataError);
}

TEST_CASE("a model that can't be read leaves the one before as it was") {
  const ace::tests::TestGpu gpu;
  const ace::tests::MadeData data({"box.x", "nn.x"});
  ace::assets::WriteFile(data.Path() / "models" / "nn.x", "no model");
  Models models(gpu.Get(), data.Path());
  ModelView view(models, {}, {}, "box.x");
  const auto* const mesh = view.MakeScene().items.front().mesh;
  CHECK_THROWS_AS(view.Step(1), ace::assets::DataError);
  CHECK(view.Subject() == "box.x");
  CHECK(view.MakeScene().items.front().mesh == mesh);
}

TEST_CASE("sliders turn a model and bring it nearer") {
  const ace::tests::TestGpu gpu;
  const ace::tests::MadeData data({"box.x"});
  Models models(gpu.Get(), data.Path());
  ModelView view(models, {}, {}, "box.x");
  const float before = view.MakeScene().camera.far;
  FoundControl<Slider>(view, "Turn").set(-90.0f);
  FoundControl<Slider>(view, "Tilt").set(0.0f);
  view.Advance(1.0f, false);
  const auto camera = view.MakeScene().camera;
  CHECK_THAT(camera.orientation.forward.x, WithinAbs(-1.0, 0.001));
  FoundControl<Slider>(view, "Distance").set(10.0f);
  CHECK(view.MakeScene().camera.far > before);
  // However long it has turned, the slider shows where that has brought it.
  FoundControl<Switch>(view, "Turn around (Space)").set(true);
  for (int second = 0; second < 30; ++second) {
    view.Advance(1.0f, false);
  }
  const auto turn = FoundControl<Slider>(view, "Turn");
  CHECK(turn.value >= turn.low);
  CHECK(turn.value <= turn.high);
}

TEST_CASE("only a model that is an effect has a time") {
  const ace::tests::TestGpu gpu;
  const ace::tests::MadeData data({"box.x", "ring.x"}, {"ring.bmp"});
  Models models(gpu.Get(), data.Path());
  ModelView box(models, {}, {}, "box.x");
  CHECK_FALSE(FindControl<Slider>(box, "Ticks").has_value());
  ModelView ring(models, {}, {}, "ring.x");
  FoundControl<Slider>(ring, "Ticks").set(20.0f);
  ring.Advance(1.0f, false);
  CHECK(FoundControl<Slider>(ring, "Ticks").value == 20.0f);
}

TEST_CASE("a model hands on the look it was given") {
  const ace::tests::TestGpu gpu;
  const ace::tests::MadeData data({"box.x"});
  Models models(gpu.Get(), data.Path());
  const ShownLook look{.detail = {.glow = false, .skyLight = true}};
  const ModelView view(models, {}, look, "box.x");
  CHECK(view.Look() == look);
}
