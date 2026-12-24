#include "game/MadeCourse.hpp"
#include "game/camera/ReplayCamera.hpp"
#include "game/course/Road.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

using ace::game::CarState;
using ace::game::Course;
using ace::game::Random;
using ace::game::ReplayCamera;

TEST_CASE("a replay is never seen from below the ground") {
  // Its first segment leans just above the ground, so that much of what is
  // beside the road is below the ground.
  Course course = ace::tests::RingCourse(3000.0f);
  course.segments.front().control.y = 200.0f;
  constexpr float LOWEST = ReplayCamera::LOWEST;
  constexpr int STEPS = 40;
  constexpr std::uint64_t SEEDS = 60;
  std::array<int, ReplayCamera::SHOTS> atLowest{};
  for (std::uint64_t seed = 1; seed <= SEEDS; ++seed) {
    CAPTURE(seed);
    const auto carAt = [&course](float along) {
      CarState car{
          .place = ace::game::PlaceOnRoad(along, ace::game::ROAD_MIDDLE, 0.0f),
      };
      car.pose = ace::game::PoseOnRoad(course, car.place);
      return car;
    };
    ReplayCamera camera{Random(seed)};
    camera.Start(course, carAt(0.3f));
    for (int step = 0; step < STEPS; ++step) {
      const CarState car =
          carAt(0.3f + 0.4f * static_cast<float>(step) / STEPS);
      camera.Advance(course, car);
      const auto& [position, orientation] = camera.Place();
      REQUIRE(position.y >= LOWEST);
      if (position.y == LOWEST) {
        ++atLowest.at(static_cast<std::size_t>(camera.CurrentShot()));
      }
      // It looks at the car all the same, swaying a little.
      const auto toCar = car.pose.position - position;
      CHECK(Dot(toCar, orientation.forward) > 0.95f * Length(toCar));
    }
  }
  // That one would go there again and again.
  CHECK(atLowest.at(static_cast<std::size_t>(ReplayCamera::Shot::SPIRAL)) > 20);
}
