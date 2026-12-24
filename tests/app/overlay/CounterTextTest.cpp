#include "app/display/FrameRate.hpp"
#include "app/overlay/CounterText.hpp"
#include "platform/input/TouchLayout.hpp"
#include "render/TestGpu.hpp"
#include "render/gpu/Scene.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <string>
#include <vector>

using ace::app::CounterText;
using ace::app::FrameRate;
using ace::platform::WindowShape;
using ace::render::FlatItem;
using ace::render::Rectangle;
using ace::render::Scene;
using ace::tests::TestGpu;
using Catch::Approx;

namespace {

  // All that is drawn, as one.
  Rectangle Around(const std::vector<FlatItem>& flats) {
    REQUIRE(!flats.empty());
    Rectangle all = flats.front().to;
    for (const FlatItem& flat : flats) {
      all.left = std::min(all.left, flat.to.left);
      all.top = std::min(all.top, flat.to.top);
      all.right = std::max(all.right, flat.to.right);
      all.bottom = std::max(all.bottom, flat.to.bottom);
    }
    return all;
  }

}  // namespace

TEST_CASE("the counter tells the rate and the slowest picture's time") {
  CHECK(CounterText::LinesFor({.rate = 60, .slowest = 88.2}) ==
        std::vector<std::string>{"FrameRate: 60", "FrameTime: 88.2ms"});
  CHECK(CounterText::LinesFor({.rate = 165, .slowest = 6.0606}) ==
        std::vector<std::string>{"FrameRate: 165", "FrameTime: 6.1ms"});
}

TEST_CASE("the counter is in the window's upper left corner, over all") {
  const TestGpu gpu;
  CounterText counter(gpu.Get());
  // Points to a pixel: a wide window, one that stands, and a sharp screen's.
  const float scale = GENERATE(1.0f, 2.0f);
  const WindowShape window = GENERATE(WindowShape{.width = 1280, .height = 720},
                                      WindowShape{.width = 834, .height = 1210},
                                      WindowShape{.width = 640, .height = 480});
  CAPTURE(scale, window.width);
  Scene scene;
  scene.top.push_back({});
  const Rectangle told =
      counter.AddTo(scene, {.rate = 60, .slowest = 16.7}, window, scale);
  // Over what was there before, in the window's own pixels.
  CHECK(scene.top.front().texture == nullptr);
  CHECK(scene.flats.empty());
  scene.top.erase(scene.top.begin());
  const Rectangle all = Around(scene.top);
  CHECK(all.left >= 0.0f);
  CHECK(all.top >= 0.0f);
  const float unit =
      std::min(window.width / 640.0f, window.height / 480.0f) * scale;
  CHECK(all.left <= std::max(10.0f * unit, 18.0f * scale));
  CHECK(all.top <= 10.0f * unit);
  CHECK(all.right <= 180.0f * unit);
  CHECK(all.bottom <= 40.0f * unit);
  // It tells how far that goes, as parts of the window.
  CHECK(told.right * window.width * scale == Approx(all.right));
  CHECK(told.bottom * window.height * scale == Approx(all.bottom));
  // Two lines that can be read.
  CHECK(all.bottom - all.top >= 20.0f * unit);
}

TEST_CASE("the counter keeps clear of what the screen's edges hide") {
  const TestGpu gpu;
  CounterText counter(gpu.Get());
  const auto cornerOf = [&](const WindowShape& window) {
    Scene scene;
    counter.AddTo(scene, {.rate = 60, .slowest = 16.7}, window, 3.0f);
    return Around(scene.top);
  };
  const WindowShape plain{.width = 874, .height = 402};
  WindowShape cut = plain;
  cut.left = 62.0f;
  cut.top = 10.0f;
  const Rectangle before = cornerOf(plain);
  const Rectangle after = cornerOf(cut);
  CHECK(after.left >= 40.0f * 3.0f);
  CHECK(after.left <= 50.0f * 3.0f);
  // Where nothing is told of, the corner can still be round.
  CHECK(before.left >= 9.0f * 3.0f);
  CHECK(after.top == Approx(before.top + 10.0f * 3.0f).margin(1.0));
}

TEST_CASE("a window without a height has no counter") {
  const TestGpu gpu;
  CounterText counter(gpu.Get());
  Scene scene;
  counter.AddTo(scene, {.rate = 60, .slowest = 16.7}, {}, 1.0f);
  CHECK(scene.top.empty());
}
