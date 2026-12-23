#include "PlayerCourses.hpp"
#include "game/MadeCourse.hpp"
#include "game/base/Random.hpp"
#include "game/course/CourseDressing.hpp"
#include "game/course/Road.hpp"
#include "render/course/Scenery.hpp"
#include "render/course/Searchlights.hpp"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

using ace::game::Course;
using ace::game::Searchlight;
using ace::math::Vector3;
using ace::render::KeepOffTheRoad;
using ace::render::Placement;
using ace::render::PlaceSearchlight;

namespace {

  constexpr float ACROSS = 0.5f * std::numbers::pi_v<float>;

  // Points all over the road, its walls and roofs too.
  std::vector<Vector3> PointsOf(const Course& course) {
    constexpr int ALONG = 60;
    std::vector<Vector3> points;
    for (std::size_t i = 0; i + 1 < course.segments.size(); ++i) {
      for (int step = 0; step < ALONG; ++step) {
        for (int lane = 0; lane < 7; ++lane) {
          if (course.segments.at(i).surfaces.at(
                  static_cast<std::size_t>(lane)) == 0) {
            continue;
          }
          for (const float across : {0.0f, 0.25f, 0.5f, 0.75f, 0.999f}) {
            const float along = static_cast<float>(step) / ALONG;
            points.push_back(PositionInWorld(
                course, ace::game::PlaceOnRoad(
                            static_cast<float>(i) + along,
                            static_cast<float>(lane) + across, 0.0f)));
          }
        }
      }
    }
    return points;
  }

  // Whether the beam, 6,000 long and 200 to each side at its far end, comes
  // upon one of the points while it sways to both sides and back.
  bool Meets(const Course& course, const std::vector<Vector3>& points,
             const Searchlight& light) {
    // It sways once in 314 ticks.
    for (int step = 0; step < 35; ++step) {
      const Placement beam =
          PlaceSearchlight(course, light, 9.0f * static_cast<float>(step));
      for (const Vector3& point : points) {
        const Vector3 there = point - beam.position;
        const float along = Dot(there, beam.orientation.up);
        if (along > 0.0f && along < 6000.0f &&
            Length(there - along * beam.orientation.up) <
                200.0f * along / 6000.0f) {
          return true;
        }
      }
    }
    return false;
  }

}  // namespace

TEST_CASE("a searchlight that is clear of the road stays as it is") {
  const Course course = ace::tests::StraightCourse();
  const std::vector<Searchlight> lights{
      {.position = 0.5f, .sideways = 2000.0f, .turn = ACROSS, .phase = 3.0f},
      {.position = 1.2f, .sideways = -1500.0f, .turn = 1.0f},
  };
  CHECK(KeepOffTheRoad(course, lights) == lights);
}

TEST_CASE("a searchlight that sways through the road sways another way") {
  // The road is 1,000 up and 420 wide with its walls.
  const Course course = ace::tests::StraightCourse();
  const Searchlight light{
      .position = 0.5f,
      .sideways = 500.0f,
      .turn = ACROSS,
      .phase = 3.0f,
  };
  const std::vector<Vector3> points = PointsOf(course);
  REQUIRE(Meets(course, points, light));

  const std::vector<Searchlight> clear =
      KeepOffTheRoad(course, std::array{light});
  REQUIRE(clear.size() == 1);
  CHECK_FALSE(Meets(course, points, clear.front()));
  CHECK(clear.front().turn != light.turn);
  // From the same place, in time with what it did.
  CHECK(clear.front().position == light.position);
  CHECK(clear.front().sideways == light.sideways);
  CHECK(clear.front().phase == light.phase);
}

TEST_CASE("a searchlight below the road moves out from under it") {
  const Course course = ace::tests::StraightCourse();
  const Searchlight light{.position = 0.5f, .sideways = 100.0f};
  const std::vector<Vector3> points = PointsOf(course);
  REQUIRE(Meets(course, points, light));

  const std::vector<Searchlight> clear =
      KeepOffTheRoad(course, std::array{light});
  REQUIRE(clear.size() == 1);
  CHECK_FALSE(Meets(course, points, clear.front()));
  // No farther than it takes.
  CHECK(std::abs(clear.front().sideways) < 1000.0f);
}

TEST_CASE("no searchlight of the game's courses shines through a road") {
  std::vector<Course> courses = ace::tests::PlayerCourses();
  // The two with the most of them in the way: 1-4 and 4-6.
  courses = {courses.at(3), courses.at(23)};
  int met = 0;
  for (const Course& course : courses) {
    const std::vector<Vector3> points = PointsOf(course);
    ace::game::Random random(1);
    const auto lights = DressCourse(course, random).searchlights;
    const auto clear = KeepOffTheRoad(course, lights);
    CHECK(clear.size() == lights.size());
    for (const Searchlight& light : lights) {
      met += Meets(course, points, light) ? 1 : 0;
    }
    for (const Searchlight& light : clear) {
      CHECK_FALSE(Meets(course, points, light));
    }
  }
  CHECK(met > 0);
}
