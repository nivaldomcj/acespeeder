// The laws of the track's zones, as in docs/original.md.
#include "PlayerCourses.hpp"
#include "game/MadeCourse.hpp"
#include "game/car/Car.hpp"
#include "game/car/Walls.hpp"
#include "game/car/Zones.hpp"
#include "game/course/Road.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>

using ace::game::Car;
using ace::game::CarInput;
using ace::game::CarState;
using ace::game::Course;
using ace::game::FULL_POWER;
using ace::game::PlaceOnRoad;
using ace::game::ROAD_MIDDLE;
using ace::game::TrackZone;
using ace::game::ZoneKind;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

  constexpr CarInput BUTTON{.button = true};

  // A zone of 200 units in the middle of the straight's second segment, as
  // wide as four tenths of the road.
  Course WithZone(ZoneKind kind) {
    Course course = ace::tests::StraightCourse();
    TrackZone zone{
        .kind = kind,
        .segment = 1,
        .begin = 0.5f,
        .end = 0.52f,
        .left = 0.3f,
        .right = 0.7f,
    };
    if (kind == ZoneKind::RAMP) {
      zone.flight = {
          .ticks = 40.0f,
          .control = PlaceOnRoad(1.7f, ROAD_MIDDLE, 100.0f),
          .landing = PlaceOnRoad(2.1f, ROAD_MIDDLE, 30.0f),
      };
    }
    course.zones.push_back(zone);
    return course;
  }

  // Just before the zone, after 4,900 units with the button held, which is
  // as fast as it gets.
  Car Approaching(const Course& course, int machine, float across = 0.5f) {
    CarState state = Car(course, 1.0f, machine, FULL_POWER).State();
    state.place.across = across;
    Car car(state);
    while (car.State().place.along < 0.49f) {
      car.Advance(course, BUTTON);
    }
    CHECK(car.Push() == 1.0f);
    CHECK(Length(car.State().velocity) > 35.0f);
    return car;
  }

}  // namespace

TEST_CASE("a boost pad pushes for 8 ticks after the car has left it") {
  const int machine = GENERATE(range(0, 8));
  CAPTURE(machine);
  constexpr std::array STRENGTHS{
      8.0f, 6.0f, 10.0f, 8.0f, 10.0f, 6.0f, 8.0f, 10.0f,
  };
  const float strength = STRENGTHS.at(static_cast<std::size_t>(machine));
  const Course course = WithZone(ZoneKind::BOOST);
  const Course plain = ace::tests::StraightCourse();
  Car car = Approaching(course, machine);
  Car without = Approaching(plain, machine);
  int ticksInside = 0;
  int pushes = 0;
  float gain = 0.0f;
  for (int tick = 0; tick < 40; ++tick) {
    ticksInside += car.Advance(course, BUTTON).isInZone ? 1 : 0;
    without.Advance(plain, BUTTON);
    const float more = car.State().velocity.z - without.State().velocity.z;
    // Each push is there before the tick's drag.
    if (std::abs(more - (gain + strength) * 0.88f) < 0.01f) {
      ++pushes;
    }
    gain = more;
  }
  CHECK(ticksInside >= 2);
  // One in every tick inside but the first, and 8 more.
  CHECK(pushes == ticksInside - 1 + 8);
  CHECK(!car.State().zone.isActive);
}

TEST_CASE("a pad and a jump push a machine as its own strength says") {
  ace::game::CarState car{
      .machine = 1,
      .strength =
          ace::game::MachineStrength{
              .topThrust = 2.8f,
              .boost = 9.0f,
              .jump = 4.5f,
          },
      .zone = {.isActive = true, .age = 0},
  };
  SECTION("a boost pad") {
    ace::game::PushByZone(car);
    CHECK(car.velocity == ace::math::Vector3{.z = 9.0f});
  }
  SECTION("a jump") {
    car.zone.kind = ZoneKind::JUMP;
    ace::game::PushByZone(car);
    CHECK(car.velocity == ace::math::Vector3{.y = 4.5f, .z = 4.5f});
  }
  SECTION("without one, as the original's") {
    car.strength.reset();
    ace::game::PushByZone(car);
    CHECK(car.velocity == ace::math::Vector3{.z = 6.0f});
  }
}

TEST_CASE("a zone works only close to the ground and between its sides") {
  const Course course = WithZone(ZoneKind::BOOST);
  const auto isTaken = [&](float along, float across, float height) {
    CarState state = Car(course, 1.0f + along, 0, FULL_POWER).State();
    state.place.across = across;
    state.place.height = height;
    return Car(state).Advance(course, {}).isInZone;
  };
  CHECK(isTaken(0.51f, 0.5f, 20.0f));
  CHECK(isTaken(0.51f, 0.5f, 29.0f));
  CHECK(!isTaken(0.51f, 0.5f, 31.0f));
  CHECK(!isTaken(0.51f, 0.29f, 20.0f));
  CHECK(!isTaken(0.51f, 0.71f, 20.0f));
  CHECK(!isTaken(0.49f, 0.5f, 20.0f));
  CHECK(!isTaken(0.53f, 0.5f, 20.0f));
}

TEST_CASE("a jump throws the car up, and it comes down further on") {
  const int machine = GENERATE(range(0, 8));
  CAPTURE(machine);
  const Course course = WithZone(ZoneKind::JUMP);
  Car car = Approaching(course, machine);
  float highest = 0.0f;
  int ticksInAir = 0;
  int landings = 0;
  for (int tick = 0; tick < 80; ++tick) {
    landings += car.Advance(course, BUTTON).hasLanded ? 1 : 0;
    highest = std::max(highest, car.State().place.height);
    ticksInAir += car.State().isInAir ? 1 : 0;
  }
  CHECK(landings == 1);
  struct Flight {
    float height = 0.0f;
    int ticks = 0;
  };
  constexpr Flight LOW{.height = 65.0f, .ticks = 20};
  constexpr Flight MIDDLE{.height = 128.0f, .ticks = 26};
  constexpr Flight HIGH{.height = 198.0f, .ticks = 32};
  constexpr std::array FLIGHTS{
      MIDDLE, LOW, HIGH, MIDDLE, HIGH, LOW, MIDDLE, HIGH,
  };
  const Flight& flight = FLIGHTS.at(static_cast<std::size_t>(machine));
  CHECK_THAT(highest - ace::game::DRIVING_HEIGHT,
             WithinRel(flight.height, 0.05f));
  CHECK(std::abs(ticksInAir - flight.ticks) <= 2);
}

TEST_CASE("a ramp carries the car to its landing, whatever the player does") {
  const Course course = WithZone(ZoneKind::RAMP);
  Car car = Approaching(course, 0, 0.4f);
  while (!car.Advance(course, BUTTON).isInZone) {
  }
  const CarState takeOff = car.State();
  CHECK(takeOff.zone.isActive);
  CHECK(takeOff.steering == 0.0f);

  float highest = 0.0f;
  int ticks = 0;
  float lastAlong = 0.0f;
  while (car.State().zone.isActive) {
    REQUIRE(ticks < 100);
    const auto& place = car.State().place;
    lastAlong = static_cast<float>(place.segment) + place.along;
    highest = std::max(highest, place.height);
    car.Advance(course, {.left = true});
    ++ticks;
  }
  // The tick that ends the flight is a tick of driving again.
  CHECK(ticks == 40);
  CHECK(highest > 35.0f);
  CHECK(highest < 100.0f);
  // Near its landing, for the last tick of the curve is left out.
  CHECK_THAT(lastAlong, WithinAbs(2.1f, 0.03f));
  CHECK_THAT(car.State().place.across, WithinAbs(0.5f, 0.03f));

  // 50 along the nose, less that tick's drag.
  CHECK_THAT(car.State().velocity.z, WithinAbs(50.0f * 0.88f, 5.0f));
  CHECK_THAT(car.State().steering, WithinAbs(-0.004f, 1e-6f));
}

TEST_CASE("every gap of the game has a ramp that leads over it") {
  int flights = 0;
  for (const Course& course : ace::tests::PlayerCourses()) {
    for (const TrackZone& zone : course.zones) {
      if (zone.kind != ZoneKind::RAMP) {
        continue;
      }
      ++flights;
      const float along = 0.5f * (zone.begin + zone.end);
      CarState state =
          Car(course, static_cast<float>(zone.segment) + along, 0, FULL_POWER)
              .State();
      state.place.across = 0.5f * (zone.left + zone.right);
      Car car(state);
      REQUIRE(car.Advance(course, {}).isInZone);
      // The car is let go above the road, and comes down on it.
      bool hasLanded = false;
      for (int tick = 0; tick < 150; ++tick) {
        hasLanded = car.Advance(course, BUTTON).hasLanded || hasLanded;
        REQUIRE(car.State().isOnCourse);
      }
      CHECK(hasLanded);
    }
  }
  CHECK(flights == 17);
}
