#include "Differences.hpp"
#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "game/MadeCourse.hpp"
#include "render/course/CourseMesh.hpp"
#include "render/course/HeightsOver.hpp"
#include "render/course/Scenery.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using ace::game::Building;
using ace::game::Course;
using ace::game::Gate;
using ace::math::Orientation;
using ace::math::Vector3;
using ace::render::BuildPads;
using ace::render::Look;
using ace::render::PadLook;
using ace::render::PlaceBuilding;
using ace::render::PlaceGate;
using ace::render::Placement;
using ace::render::PlaceSearchlight;
using ace::render::Vertex;
using ace::tests::Apart;
using ace::tests::Worst;

TEST_CASE("gates stand over the road, upright or leaning, and spin") {
  const Course course = ace::tests::RingCourse();
  Gate gate{.position = 0.5f, .scale = {.x = 1.0f, .y = 1.0f, .z = 2.0f}};
  const Placement upright = PlaceGate(course, gate, 100.0f);
  CHECK(Length(upright.position -
               Vector3{.x = -750.0f, .y = 200.0f, .z = 750.0f}) < 0.001f);
  CHECK(upright.orientation.up == Vector3{.y = 1.0f});
  CHECK(upright.scale.z == 2.0f);

  gate.followsSlope = true;
  const Placement leaning = PlaceGate(course, gate, 0.0f);
  CHECK(std::abs(leaning.orientation.up.y - 0.8660254f) < 1.0e-5f);
  // A quarter turn after 10 ticks.
  gate.spin = 0.157079633f;
  const Placement spun = PlaceGate(course, gate, 10.0f);
  CHECK(Length(spun.orientation.forward - leaning.orientation.forward) <
        1.0e-5f);
  CHECK(Length(spun.orientation.up - leaning.orientation.right) < 1.0e-5f);
}

TEST_CASE("buildings stand beside the road, on the ground") {
  const Course course = ace::tests::RingCourse();
  const Building building{.position = 0.5f, .sideways = 100.0f, .turn = 0.25f};
  const Placement placement = PlaceBuilding(course, building);
  const float side = 100.0f * 0.70710678f;
  CHECK(Length(placement.position -
               Vector3{.x = -750.0f + side, .z = 750.0f - side}) < 0.001f);
  // Turned from along the road to its right.
  CHECK(Length(placement.orientation.forward -
               Vector3{.x = 0.70710678f, .z = -0.70710678f}) < 0.002f);
}

TEST_CASE("searchlights stand on the ground and sway") {
  const Course course = ace::tests::RingCourse();
  ace::render::Searchlight light{.position = 2.0f, .sideways = -2000.0f};
  const Placement still = PlaceSearchlight(course, light, 0.0f);
  // Outside the ring, whose road runs along -z there.
  CHECK(Length(still.position - Vector3{.x = 3000.0f}) < 0.001f);
  CHECK(Apart(still.orientation, {}) < 1.0e-6f);
  // Farthest after a quarter of its swaying: 0.4 radians.
  const Placement far = PlaceSearchlight(course, light, 78.5398f);
  CHECK(std::abs(far.orientation.up.z - std::sin(0.4f)) < 1.0e-4f);
  light.turn = 1.57079633f;
  const Placement aside = PlaceSearchlight(course, light, 78.5398f);
  CHECK(std::abs(aside.orientation.up.x - std::sin(0.4f)) < 1.0e-4f);
}

TEST_CASE("a pad lies on its zone and its picture changes") {
  Course course = ace::tests::RingCourse();
  // A tenth of the second segment, in the right half of the floor, from a
  // little before the segment's start.
  course.zones.push_back({
      .segment = 1,
      .begin = -0.05f,
      .end = 0.05f,
      .left = 0.5f,
      .right = 1.0f,
  });
  const std::vector<std::vector<Vertex>> pads = BuildPads(course);
  REQUIRE(pads.size() == 1);
  const std::vector<Vertex>& pad = pads.front();
  REQUIRE(pad.size() == 6);
  for (const std::size_t first : {std::size_t{0}, std::size_t{3}}) {
    const Vector3& a = pad.at(first).position;
    const Vector3 front =
        Cross(pad.at(first + 1).position - a, pad.at(first + 2).position - a);
    CHECK(Normalized(front).y > 0.9f);
  }
  // From 0 to 30 units right of the middle, 5 above the road.
  const Vector3& nearRight = pad.at(2).position;
  CHECK(nearRight.x < 0.0f);
  CHECK(nearRight.z < 1000.0f);
  CHECK(pad.at(1).position.x > 0.0f);
  CHECK(std::abs(pad.at(0).position.y - 5.0f) < 0.001f);

  CHECK(PadLook(0.0f).moveU == 0.0f);
  // Each picture lasts 12 / 1.65 = 7.3 ticks.
  CHECK(PadLook(7.0f).moveU == 0.0f);
  CHECK(PadLook(8.0f).moveU == 0.25f);
  const Look later = PadLook(7.3f * (16 + 6));
  CHECK(later.moveU == 0.5f);
  CHECK(later.moveV == 0.25f);
}

namespace {

  // How high the pads lie over the road that the game drives on.
  constexpr float PADS_HEIGHT = 5.0f;

  void CheckPads(const std::vector<Course>& courses) {
    float worst = 0.0f;
    for (const Course& course : courses) {
      const auto pads = BuildPads(course);
      REQUIRE(pads.size() == course.zones.size());
      // The original's: two triangles each.
      CHECK(std::ranges::all_of(
          pads, [](const auto& pad) { return pad.size() == 6; }));
      const auto close = BuildPads(course, 1.0f);
      REQUIRE(close.size() == course.zones.size());
      for (std::size_t i = 0; i < close.size(); ++i) {
        for (const float height :
             ace::tests::HeightsOver(course, course.zones.at(i), close.at(i))) {
          worst = Worst({worst, std::abs(height - PADS_HEIGHT)});
        }
      }
    }
    // The road is as far off at the most, so they can't meet.
    CHECK(worst < 1.6f);
  }

}  // namespace

TEST_CASE("the game's courses have a pad for every zone, over the road") {
  CheckPads(ace::tests::PlayerCourses());
}

TEST_CASE("the remix's courses have a pad for every zone, over the road") {
  CheckPads(ace::tests::RemixCourses());
}

TEST_CASE("a pad lies over the road all along a bend, if asked to") {
  // As wide as the road and 1,000 long, where it banks.
  Course bend = ace::tests::BankedBend();
  bend.zones = {{.segment = 0, .begin = 0.3f, .end = 0.5f, .right = 1.0f}};
  const auto heights = [&](float farthest) {
    return ace::tests::HeightsOver(bend, bend.zones.front(),
                                   BuildPads(bend, farthest).at(0));
  };
  const auto [low, high] = std::ranges::minmax(heights(1.0f));
  CHECK(low > PADS_HEIGHT - 1.3f);
  CHECK(high < PADS_HEIGHT + 1.3f);
  // The original's two triangles would lie in such a road.
  CHECK(std::ranges::min(heights(ace::render::ANY_DISTANCE)) < 0.0f);
}

TEST_CASE("the game's gates and buildings stand where the original puts them") {
  // Made by the original's own functions (analysis/phase2/tracer).
  std::istringstream lines(ace::assets::ReadTextFile(
      ace::tests::LocalPath("analysis/phase2/courses/scenery_places.txt")));
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  std::map<std::size_t, std::size_t> gates;
  std::map<std::size_t, std::size_t> buildings;
  float farthest = 0.0f;
  float mostTurned = 0.0f;
  std::size_t count = 0;
  std::size_t number = 0;
  std::string name;
  while (lines >> std::dec >> number >> name) {
    const auto vector = [&] {
      std::array<float, 3> values{};
      for (float& value : values) {
        std::uint32_t bits = 0;
        lines >> std::hex >> bits;
        value = std::bit_cast<float>(bits);
      }
      return Vector3{.x = values.at(0), .y = values.at(1), .z = values.at(2)};
    };
    const Vector3 position = vector();
    const Vector3 right = vector();
    const Vector3 up = vector();
    const Vector3 forward = vector();
    const Vector3 scale = vector();

    const Course& course = courses.at(number);
    Placement placement;
    if (name.starts_with("gate")) {
      const Gate& gate = course.gates.at(gates[number]++);
      CHECK(name == std::format("gate{}.x", gate.model + 1));
      placement = PlaceGate(course, gate, 0.0f);
    } else {
      const Building& building = course.buildings.at(buildings[number]++);
      CHECK(name == std::format("build{}.x", building.model + 1));
      placement = PlaceBuilding(course, building);
    }
    farthest = Worst({
        farthest,
        Length(placement.position - position),
    });
    mostTurned = Worst({
        mostTurned,
        Apart(placement.orientation,
              {.right = right, .up = up, .forward = forward}),
    });
    CHECK(placement.scale == scale);
    ++count;
  }
  CHECK(count == 92 + 507);
  INFO("farthest " << farthest << ", most turned " << mostTurned);
  CHECK(farthest < 0.02f);
  CHECK(mostTurned < 0.00001f);
}
