#include "app/display/PictureFrame.hpp"
#include "app/overlay/CourseMap.hpp"
#include "app/overlay/DrawnMap.hpp"
#include "app/overlay/RaceMap.hpp"
#include "assets/formats/Picture.hpp"
#include "game/MadeCourse.hpp"
#include "render/TestGpu.hpp"
#include "render/gpu/Renderer.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

using ace::app::CourseMap;
using ace::app::DrawnMap;
using ace::app::PictureFrame;
using ace::app::Point;
using ace::app::RaceMap;
using ace::assets::Picture;
using ace::render::FlatItem;
using ace::render::Scene;
using ace::tests::TestGpu;
using Catch::Approx;

namespace {

  constexpr float LEFT = 530.0f;
  constexpr float TOP = 365.0f;

  // A map in its place with every machine at the middle, but for the player's
  // at the left edge and another one's at the right.
  RaceMap Shown() {
    RaceMap shown{
        .place =
            {
                .left = LEFT,
                .top = TOP,
                .right = LEFT + RaceMap::SIDE,
                .bottom = TOP + RaceMap::SIDE,
            },
        .machines = {},
    };
    shown.machines.fill({.x = 0.5f, .y = 0.5f});
    shown.machines.front() = {.x = CourseMap::EDGE, .y = 0.5f};
    shown.machines.back() = {.x = 1.0f - CourseMap::EDGE, .y = 0.5f};
    return shown;
  }

  // The color at a point of the map, in a picture so many times as large as
  // the original's.
  std::array<int, 3> At(const Picture& picture, const Point& point, int scale) {
    const auto pixel = [scale](float edge, float part) {
      return static_cast<std::size_t>((edge + part * RaceMap::SIDE) *
                                      static_cast<float>(scale));
    };
    const std::size_t place =
        (pixel(TOP, point.y) * picture.width + pixel(LEFT, point.x)) *
        Picture::BYTES_PER_PIXEL;
    return {
        picture.pixels.at(place),
        picture.pixels.at(place + 1),
        picture.pixels.at(place + 2),
    };
  }

}  // namespace

TEST_CASE("the map is drawn with its road, its start and the machines") {
  const TestGpu gpu;
  constexpr int SCALE = 3;
  // Ends where it starts, at the left edge.
  DrawnMap map(gpu.Get(), ace::tests::RingCourse());
  const PictureFrame frame{.scale = {.across = SCALE, .down = SCALE}};
  map.SetScale(frame.scale);
  const auto draw = [&](const RaceMap& shown) {
    Scene scene;
    scene.background = {.red = 0.0f, .green = 0.5f, .blue = 0.0f};
    map.Add(scene.flats, shown, frame);
    return ace::render::PictureRenderer(gpu.Get()).Draw(scene, 640 * SCALE,
                                                        480 * SCALE);
  };
  RaceMap shown = Shown();
  // The others all in the middle, where there is no road.
  shown.machines.back() = {.x = 0.5f, .y = 0.5f};
  shown.machines.front() = {.x = 0.5f, .y = 0.5f};
  Picture picture = draw(shown);

  const auto [red, green, blue] =
      At(picture, {.x = 0.5f, .y = CourseMap::EDGE}, SCALE);
  CHECK(std::min({red, green, blue}) > 230);
  // Dark beside it, and then the ground of the race again.
  const auto beside =
      At(picture, {.x = 0.5f, .y = CourseMap::EDGE + 0.02f}, SCALE);
  CHECK(beside.at(1) < 100);
  constexpr std::array GROUND{0, 128, 0};
  CHECK(At(picture, {.x = 0.5f, .y = CourseMap::EDGE + 0.15f}, SCALE) ==
        GROUND);
  CHECK(At(picture, {.x = 0.02f, .y = 0.02f}, SCALE) == GROUND);
  // The start's line reaches out to the sides of the road.
  const std::array start =
      At(picture, {.x = CourseMap::EDGE + 0.035f, .y = 0.5f}, SCALE);
  CHECK(std::ranges::min(start) > 230);
  CHECK(At(picture, {.x = 1.0f - CourseMap::EDGE - 0.035f, .y = 0.5f}, SCALE) !=
        start);
  // The player's machine in front of the others.
  const std::array player = At(picture, {.x = 0.5f, .y = 0.5f}, SCALE);
  // In the orange of the race's numbers.
  constexpr std::array ORANGE{255, 128, 64};
  CHECK(player == ORANGE);

  shown = Shown();
  picture = draw(shown);
  CHECK(At(picture, shown.machines.front(), SCALE) == player);
  const std::array other = At(picture, shown.machines.back(), SCALE);
  CHECK(other != player);
  CHECK(other.at(2) > 200);
  CHECK(other == At(picture, {.x = 0.5f, .y = 0.5f}, SCALE));
  // The player's is the larger one.
  constexpr float BETWEEN = 3.2f / RaceMap::SIDE;
  CHECK(At(picture, {.x = CourseMap::EDGE, .y = 0.5f - BETWEEN}, SCALE).at(0) >
        200);
  CHECK(At(picture, {.x = 0.5f, .y = 0.5f - BETWEEN}, SCALE).at(2) < 150);
}

TEST_CASE("the map is drawn anew for every size of the screen") {
  const TestGpu gpu;
  DrawnMap map(gpu.Get(), ace::tests::RingCourse());
  std::vector<FlatItem> flats;
  map.Add(flats, Shown(), {});
  // Nothing before it knows the scale.
  CHECK(flats.empty());
  for (const float scale : {1.0f, 2.25f, 0.5f}) {
    CAPTURE(scale);
    const PictureFrame frame{
        .scale = {.across = scale, .down = scale},
        .margin = 100.0f,
    };
    map.SetScale(frame.scale);
    flats.clear();
    map.Add(flats, Shown(), frame);
    // The road and eight machines.
    REQUIRE(flats.size() == 9);
    const FlatItem& road = flats.front();
    // Every pixel of its own on one of the screen's.
    CHECK(road.from.right == std::round(RaceMap::SIDE * scale));
    CHECK((road.to.right - road.to.left) * scale == Approx(road.from.right));
    const float left = road.to.left * scale;
    CHECK(left == Approx(std::round(left)));
    // Less than a pixel from its place in a wide picture.
    CHECK(std::abs(road.to.left - (LEFT + 100.0f)) * scale < 0.51f);
    CHECK(std::abs(road.to.top - TOP) * scale < 0.51f);
  }
}

TEST_CASE("a road that goes nowhere has a map too") {
  const TestGpu gpu;
  // All of it is one point, so there is no way for a start line to cross.
  ace::game::Course course = ace::tests::StraightCourse();
  for (ace::game::CourseSegment& segment : course.segments) {
    segment.start = {.x = 300.0f, .y = 1000.0f, .z = 200.0f};
    segment.control = segment.start;
  }
  for (const ace::game::Course& made : {course, ace::game::Course{}}) {
    DrawnMap map(gpu.Get(), made);
    CHECK(std::ranges::all_of(map.Map().Road(), [](const Point& point) {
      return point == Point{.x = 0.5f, .y = 0.5f};
    }));
    map.SetScale({});
    std::vector<FlatItem> flats;
    map.Add(flats, Shown(), {});
    CHECK(flats.size() == 9);
  }
}
