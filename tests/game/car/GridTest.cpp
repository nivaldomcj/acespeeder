// Where the cars start, and the player's place in a race, on courses of our
// own. On the real ones: OpponentReferenceTest.cpp.
#include "game/MadeCourse.hpp"
#include "game/car/Grid.hpp"
#include "game/car/Walls.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cstddef>
#include <vector>

using ace::game::Car;
using ace::game::CARS;
using ace::game::CarState;
using ace::game::Course;
using ace::game::FULL_POWER;
using ace::game::RoadKind;
using ace::game::SELF_DRIVING_MACHINE;
using Catch::Matchers::WithinAbs;

namespace {

  // How far along the whole race a car is, in segments.
  double Distance(const Course& course, const CarState& car) {
    const auto segments = static_cast<int>(course.segments.size()) - 1;
    return double{car.place.along} + car.place.segment + car.lap * segments;
  }

  // A car of a grid, so far along the race.
  Car Moved(const Car& car, int lap, int segment, float along) {
    CarState state = car.State();
    state.lap = lap;
    state.place.segment = segment;
    state.place.along = along;
    return Car(state);
  }

}  // namespace

TEST_CASE("the grid puts the player at the start and the others ahead") {
  // A start halfway along the last of 4 segments; the last car 0.75 x
  // (1 - 60 / 90) of the race ahead of it: 3.5 to 4.5.
  const Course course = ace::tests::RingCourse();
  const std::vector<Car> cars = ace::game::LineUp(course, 70.0f);
  REQUIRE(cars.size() == CARS);
  const CarState& player = cars.front().State();
  CHECK(player.place.segment == 3);
  CHECK(player.place.along == 0.5f);
  CHECK(player.lap == 0);
  CHECK(player.power == 70.0f);
  for (std::size_t car = 0; car < cars.size(); ++car) {
    const CarState& state = cars.at(car).State();
    INFO("car " << car);
    CHECK(state.drivesItself);
    CHECK(state.machine == SELF_DRIVING_MACHINE);
    CHECK(state.place.across == 0.5f);
    CHECK(state.place.height == ace::game::DRIVING_HEIGHT);
    CHECK(state.velocity == ace::math::Vector3{});
    if (car > 0) {
      CHECK(state.power == FULL_POWER);
      // Evenly from 4 to 4.5: past the line, a lap further.
      CHECK_THAT(Distance(course, state),
                 WithinAbs(4.0 + static_cast<double>(car - 1) / 12.0, 1e-6));
      CHECK(state.lap == 1);
    }
  }
}

TEST_CASE("no car starts in a gap") {
  Course course = ace::tests::RingCourse();
  ace::tests::SetKind(course.segments.at(0), RoadKind::GAP);
  const std::vector<Car> cars = ace::game::LineUp(course, FULL_POWER);
  for (std::size_t car = 1; car < cars.size(); ++car) {
    const CarState& state = cars.at(car).State();
    INFO("car " << car);
    CHECK(state.place.segment == 1);
    // Stepped out of it 0.2 at a time, into the next one's first fifth.
    CHECK(state.place.along < 0.2f);
    CHECK(state.lap == 1);
  }
}

TEST_CASE("no car starts right on the player") {
  // Two laps, and the last car a lap ahead of the player: 0.1 behind that.
  Course course = ace::tests::RingCourse();
  course.laps = 2;
  course.rivalTime = 180.0f;
  const std::vector<Car> cars = ace::game::LineUp(course, FULL_POWER);
  const CarState& last = cars.back().State();
  CHECK(last.lap == 1);
  CHECK(last.place.segment == 3);
  CHECK_THAT(last.place.along, WithinAbs(0.4f, 1e-6f));
}

TEST_CASE(
    "the course demo's car starts halfway along the last segment but one") {
  Course course = ace::tests::RingCourse();
  Car car = ace::game::DemoCar(course);
  CHECK(car.State().place.segment == 2);
  CHECK(car.State().place.along == 0.5f);
  CHECK(car.State().drivesItself);
  CHECK(car.State().machine == 0);
  // Out of a gap.
  ace::tests::SetKind(course.segments.at(2), RoadKind::GAP);
  car = ace::game::DemoCar(course);
  CHECK(car.State().place.segment == 3);
  CHECK_THAT(car.State().place.along, WithinAbs(0.1f, 1e-6f));
}

TEST_CASE("the player's place counts the cars ahead, laps and all") {
  const Course course = ace::tests::RingCourse();
  std::vector<Car> cars = ace::game::LineUp(course, FULL_POWER);
  cars.at(0) = Moved(cars.at(0), 1, 2, 0.5f);
  for (std::size_t car = 1; car < cars.size(); ++car) {
    // All behind it.
    cars.at(car) = Moved(cars.at(car), 1, 1, 0.5f);
  }
  CHECK(ace::game::PlaceInRace(course, cars) == 1);
  // Ahead in the same segment, in a later one, a lap ahead in an earlier
  // one; level with it isn't ahead.
  cars.at(1) = Moved(cars.at(1), 1, 2, 0.6f);
  cars.at(2) = Moved(cars.at(2), 1, 3, 0.1f);
  cars.at(3) = Moved(cars.at(3), 2, 0, 0.1f);
  cars.at(4) = Moved(cars.at(4), 1, 2, 0.5f);
  CHECK(ace::game::PlaceInRace(course, cars) == 4);
}
