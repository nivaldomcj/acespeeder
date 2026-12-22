#include "game/MadeCourse.hpp"
#include "game/course/CourseDressing.hpp"
#include "game/screens/RaceScreen.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <tuple>

using ace::game::Control;
using ace::game::Controls;
using ace::game::Course;
using ace::game::CourseDressing;
using ace::game::DressCourse;
using ace::game::RaceScreen;
using ace::game::Random;

namespace {

  // A ring of 4 quarters and the segment that closes it: the original
  // counts 3 places on it.
  constexpr float PLACES = 3.0f;

}  // namespace

TEST_CASE("stretches of road are tinted in one of six colours, apart") {
  const Course course = ace::tests::RingCourse();
  std::set<std::tuple<float, float, float>> changes;
  std::size_t stretches = 0;
  for (std::uint64_t seed = 1; seed <= 200; ++seed) {
    Random random(seed);
    const CourseDressing dressing = DressCourse(course, random);
    float last = 0.5f;
    for (const auto& stretch : dressing.tinted) {
      CHECK(stretch.begin >= last);
      CHECK(stretch.end - stretch.begin >= 0.7f - 1.0e-5f);
      CHECK(stretch.end - stretch.begin < 1.2f + 1.0e-5f);
      CHECK(stretch.end <= PLACES + 0.5f);
      last = stretch.end;
      const auto& change = stretch.change;
      // One colour up by 1 and the others down by half, or the other way.
      CHECK(std::abs(change.x + change.y + change.z) < 1.0e-6f);
      CHECK(std::abs(change.x) + std::abs(change.y) + std::abs(change.z) ==
            2.0f);
      changes.emplace(change.x, change.y, change.z);
    }
    stretches += dressing.tinted.size();
  }
  CHECK(changes.size() == 6);
  // About one in four steps starts one.
  CHECK(stretches > 100);
}

TEST_CASE("one searchlight fewer than the segments, on either side") {
  const Course course = ace::tests::RingCourse();
  bool hasLeft = false;
  bool hasRight = false;
  for (std::uint64_t seed = 1; seed <= 50; ++seed) {
    Random random(seed);
    const CourseDressing dressing = DressCourse(course, random);
    REQUIRE(dressing.searchlights.size() == course.segments.size() - 2);
    for (const auto& light : dressing.searchlights) {
      CHECK(light.position >= 0.0f);
      CHECK(light.position < PLACES + 1.0f);
      CHECK(std::abs(light.sideways) >= 1500.0f);
      CHECK(std::abs(light.sideways) < 5000.0f);
      CHECK(light.turn >= 0.0f);
      CHECK(light.turn < 6.28f);
      CHECK(light.phase >= 0.0f);
      CHECK(light.phase < 1000.0f);
      hasLeft = hasLeft || light.sideways < 0.0f;
      hasRight = hasRight || light.sideways > 0.0f;
    }
  }
  CHECK(hasLeft);
  CHECK(hasRight);
}

TEST_CASE(
    "each race is dressed anew, and goes the same way whatever it wears") {
  const Course course = ace::tests::RingCourse();
  RaceScreen one(course, {}, 1);
  RaceScreen same(course, {}, 1);
  RaceScreen other(course, {}, 2);
  CHECK(one.Dressing() == same.Dressing());
  CHECK(one.Dressing() != other.Dressing());
  Controls controls;
  for (int tick = 0; tick < 400; ++tick) {
    controls.Advance(tick % 3 == 0 ? ace::game::ControlSet{Control::BUTTON}
                                   : ace::game::ControlSet{});
    one.Advance(course, controls);
    other.Advance(course, controls);
  }
  for (std::size_t car = 0; car < ace::game::CARS; ++car) {
    CHECK(one.Cars().at(car).State() == other.Cars().at(car).State());
  }
}
