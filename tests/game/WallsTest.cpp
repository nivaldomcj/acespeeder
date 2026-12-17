#include "MadeCourse.hpp"
#include "game/Car.hpp"
#include "game/Road.hpp"
#include "game/Walls.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <utility>

using ace::game::Car;
using ace::game::CarState;
using ace::game::Course;
using ace::game::FULL_POWER;
using ace::game::RoadKind;
using ace::game::WallHit;
using ace::tests::StraightCourse;
using Catch::Matchers::WithinAbs;

namespace {

  // The made-up roads are this wide, so a car comes as close as 25 units, or
  // 18 on rails.
  constexpr float WIDTH = 300.0f;
  constexpr float NEAREST = 25.0f / WIDTH;

  // In the middle of the straight, with this speed to the side.
  CarState At(const Course& course, float across, float height,
              float sideways = 0.0f) {
    CarState state = Car(course, 1.5f, 0, FULL_POWER).State();
    state.place.across = across;
    state.place.height = height;
    state.thrust = 2.0f;
    state.velocity = {.x = sideways, .z = 30.0f};
    return state;
  }

  // Not on the road any more, as the tick before has found.
  CarState Outside(const Course& course, float across, float height,
                   float sideways) {
    CarState state = At(course, across, height, sideways);
    state.isBetweenWalls = false;
    state.hasRoad = height >= 20.0f;
    state.isInAir = true;
    return state;
  }

}  // namespace

TEST_CASE("a side wall throws the car back and costs speed and power") {
  const RoadKind kind = GENERATE(RoadKind::LOW_WALLS, RoadKind::TUNNEL,
                                 RoadKind::KERBS, RoadKind::HIGH_WALLS);
  const auto [side, hit] = GENERATE(std::pair{-1.0f, WallHit::LEFT},
                                    std::pair{1.0f, WallHit::RIGHT});
  CAPTURE(static_cast<int>(kind), side);
  const Course course = StraightCourse(kind);
  Car car(At(course, 0.5f + side * 0.4f, 20.0f, side * 20.0f));
  CHECK(car.Advance(course, {}).hit == hit);
  const CarState& state = car.State();
  CHECK_THAT(state.place.across,
             WithinAbs(0.5f + side * (0.5f - NEAREST), 1e-6f));
  // Drag first, then 0.9 of it is left, and 2 the other way.
  CHECK_THAT(state.velocity.x,
             WithinAbs(side * (20.0f * 0.88f * 0.9f - 2.0f), 0.001f));
  CHECK_THAT(state.velocity.z,
             WithinAbs((30.0f * 0.88f + 1.92f * 1.65f) * 0.9f, 0.001f));
  CHECK_THAT(state.thrust, WithinAbs(1.92f * 0.97f, 1e-5f));
  CHECK_THAT(state.power, WithinAbs(99.4f, 1e-4f));
  CHECK(state.hitAge == 1);
}

TEST_CASE("a car above the wall flies over it") {
  const Course course = StraightCourse();
  // The wall is 20 high, so a car at 40 still meets it.
  Car low(At(course, 0.9f, 41.0f, 20.0f));
  CHECK(low.Advance(course, {}).hit == WallHit::RIGHT);
  Car high(At(course, 0.9f, 45.0f, 20.0f));
  CHECK(high.Advance(course, {}).hit == WallHit::NONE);
  CHECK(high.State().place.across > 1.0f - NEAREST);
  CHECK(high.State().power == FULL_POWER);
}

TEST_CASE("a tunnel has a ceiling, which costs nothing") {
  const Course course = StraightCourse(RoadKind::TUNNEL);
  CarState state = At(course, 0.5f, 110.0f);
  state.velocity.y = 30.0f;
  state.isInAir = true;
  Car car(state);
  CHECK(car.Advance(course, {}).hit == WallHit::CEILING);
  CHECK(car.State().place.height == 120.0f);
  CHECK(car.State().power == FULL_POWER);
  CHECK(car.State().hitAge == 1);
}

TEST_CASE("rails hold the car on both sides") {
  const Course course = StraightCourse(RoadKind::RAILS);
  constexpr float CLOSE = 18.0f / WIDTH;
  SECTION("its walls stand 30 up and 30 down") {
    const float height = GENERATE(-20.0f, 20.0f);
    Car car(At(course, 0.06f, height, -20.0f));
    CHECK(car.Advance(course, {}).hit == WallHit::LEFT);
    CHECK_THAT(car.State().place.across, WithinAbs(CLOSE, 1e-6f));
    CHECK(car.State().power < FULL_POWER);
  }
  SECTION("beyond them the car stays on the road all the same") {
    const float height = GENERATE(-60.0f, 60.0f);
    Car car(At(course, 0.94f, height, 20.0f));
    CHECK(car.Advance(course, {}).hit == WallHit::NONE);
    CHECK_THAT(car.State().place.across, WithinAbs(1.0f - CLOSE, 1e-6f));
    CHECK(car.State().power == FULL_POWER);
  }
  SECTION("and no farther than 100 from it") {
    CarState state = At(course, 0.5f, -98.0f);
    state.velocity.y = -20.0f;
    Car car(state);
    car.Advance(course, {});
    CHECK(car.State().place.height == -100.0f);
  }
}

TEST_CASE("from outside, a wall keeps the car out without a loss") {
  const Course course = StraightCourse();
  // Between the wall's foot and its top, coming back in. The wall is 60
  // wide.
  const float side = GENERATE(-1.0f, 1.0f);
  Car car(Outside(course, 0.5f + side * (0.5f + 0.25f), -30.0f, side * -20.0f));
  CHECK(car.Advance(course, {}).hit == WallHit::OUTSIDE);
  CHECK_THAT(car.State().place.across,
             WithinAbs(0.5f + side * (0.5f + 0.2f + NEAREST), 1e-6f));
  CHECK(!car.State().isBetweenWalls);
  CHECK(car.State().power == FULL_POWER);
}

TEST_CASE("from above, the car comes back over the wall onto the road") {
  const Course course = StraightCourse();
  Car car(Outside(course, 1.25f, 60.0f, -40.0f));
  for (int tick = 0; tick < 30; ++tick) {
    car.Advance(course, {});
  }
  CHECK(car.State().isBetweenWalls);
  CHECK(car.State().isOnCourse);
  CHECK(car.State().place.height == 20.0f);
}

TEST_CASE("a slab has no walls, only an edge") {
  const Course course = StraightCourse(RoadKind::SLAB);
  const float side = GENERATE(-1.0f, 1.0f);
  Car car(At(course, 0.5f + side * 0.45f, 20.0f, side * 20.0f));
  CHECK(car.Advance(course, {}).hit == WallHit::NONE);
  CHECK(car.State().power == FULL_POWER);
  // Over the edge, down beside it, and away.
  int ticks = 0;
  while (car.State().isOnCourse) {
    REQUIRE(ticks < 200);
    CHECK(car.Advance(course, {}).hit == WallHit::NONE);
    ++ticks;
  }
  CHECK(car.State().place.height < -150.0f);
  CHECK(std::abs(car.State().place.across - 0.5f) > 0.5f);

  // Pushed back towards the road, it can't get in from the side.
  Car under(Outside(course, 0.5f + side * 0.52f, -40.0f, side * -10.0f));
  CHECK(under.Advance(course, {}).hit == WallHit::OUTSIDE);
}

TEST_CASE("there is nothing to drive on in a gap") {
  const Course course = StraightCourse(RoadKind::GAP);
  Car car(At(course, 0.5f, 20.0f));
  int ticks = 0;
  while (car.State().isOnCourse) {
    REQUIRE(ticks < 200);
    const auto events = car.Advance(course, {});
    CHECK(events.hit == WallHit::NONE);
    CHECK(!events.hasLanded);
    ++ticks;
  }
  CHECK(car.State().isInAir);
  CHECK(!car.State().hasRoad);
  CHECK(car.State().place.height < -150.0f);
}

TEST_CASE("a car counts as off the course below the road's own steps") {
  Course course = StraightCourse(RoadKind::GAP);
  // The road ahead lies 100 lower.
  for (float& y : course.segments.at(2).startSection.y) {
    y -= 100.0f;
  }
  const auto isLostAt = [&](float height) {
    CarState state = At(course, 0.5f, height);
    state.velocity = {};
    Car car(state);
    car.Advance(course, {});
    return !car.State().isOnCourse;
  };
  CHECK(!isLostAt(-200.0f));
  CHECK(isLostAt(-255.0f));

  // The same for a road that falls by as much within the segment.
  course = StraightCourse(RoadKind::GAP);
  CHECK(isLostAt(-200.0f));
  for (float& y : course.segments.at(1).endSection.y) {
    y -= 100.0f;
  }
  for (float& y : course.segments.at(2).startSection.y) {
    y -= 100.0f;
  }
  CHECK(!isLostAt(-200.0f));
  CHECK(isLostAt(-255.0f));
}
