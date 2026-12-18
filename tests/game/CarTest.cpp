// How the car drives, against the original's measured feel and with its
// tolerances (docs/original.md, Feel).
#include "MadeCourse.hpp"
#include "game/Car.hpp"
#include "game/Road.hpp"
#include "game/Walls.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <utility>

using ace::game::Bump;
using ace::game::Car;
using ace::game::CarEvents;
using ace::game::CarInput;
using ace::game::CarState;
using ace::game::Course;
using ace::game::FULL_POWER;
using ace::game::RoadKind;
using ace::game::WallHit;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

  constexpr CarInput BUTTON{.button = true};

  // A car on the long straight, and how fast it goes.
  class Run {
  public:
    explicit Run(int machine)
        : course(ace::tests::StraightCourse()),
          car(course, 0.0f, machine, FULL_POWER) {}

    void Tick(const CarInput& input, int count = 1) {
      for (int i = 0; i < count; ++i) {
        const ace::math::Vector3 before = car.State().pose.position;
        const int segment = car.State().place.segment;
        car.Advance(course, input);
        // The straight's end is its start, somewhere else.
        if (car.State().place.segment >= segment) {
          speed = Length(car.State().pose.position - before);
        }
      }
    }

    // How many ticks it takes until the speed is past this one.
    int TicksTo(float wanted, const CarInput& input) {
      const bool isFaster = wanted > speed;
      int ticks = 0;
      while ((speed < wanted) == isFaster) {
        REQUIRE(ticks < 1000);
        Tick(input);
        ++ticks;
      }
      return ticks;
    }

    [[nodiscard]] float Speed() const {
      return speed;
    }

    [[nodiscard]] const CarState& State() const {
      return car.State();
    }

    void Launch() {
      car.Launch(course);
    }

  private:
    Course course;
    Car car;
    float speed = 0.0f;
  };

  struct Feel {
    float topSpeed = 0.0f;
    // From rest to 90 % and 99 % of it.
    int to90 = 0;
    int to99 = 0;
    // From top speed to half and to a tenth.
    int toHalf = 0;
    int toTenth = 0;
  };

  // The original's, by machine.
  Feel FeelOf(int machine) {
    constexpr Feel STRONG{
        .topSpeed = 64.66f,
        .to90 = 42,
        .to99 = 60,
        .toHalf = 25,
        .toTenth = 42,
    };
    constexpr Feel WEAK{
        .topSpeed = 57.85f,
        .to90 = 39,
        .to99 = 57,
        .toHalf = 23,
        .toTenth = 39,
    };
    constexpr Feel MIDDLE{
        .topSpeed = 61.26f,
        .to90 = 40,
        .to99 = 58,
        .toHalf = 24,
        .toTenth = 40,
    };
    constexpr Feel STRONGEST{
        .topSpeed = 68.06f,
        .to90 = 43,
        .to99 = 61,
        .toHalf = 26,
        .toTenth = 43,
    };
    constexpr std::array FEELS{
        STRONG, WEAK, MIDDLE, STRONGEST, WEAK, STRONG, MIDDLE, STRONGEST,
    };
    return FEELS.at(static_cast<std::size_t>(machine));
  }

}  // namespace

TEST_CASE("every machine speeds up and coasts like the original's") {
  const int machine = GENERATE(range(0, 8));
  CAPTURE(machine);
  const Feel feel = FeelOf(machine);
  Run run(machine);
  const int to90 = run.TicksTo(0.9f * feel.topSpeed, BUTTON);
  const int to99 = to90 + run.TicksTo(0.99f * feel.topSpeed, BUTTON);
  CHECK(std::abs(to90 - feel.to90) <= 2);
  CHECK(std::abs(to99 - feel.to99) <= 2);
  run.Tick(BUTTON, 100);
  CHECK_THAT(run.Speed(), WithinRel(feel.topSpeed, 0.02f));
  CHECK(run.State().power == FULL_POWER);

  const int toHalf = run.TicksTo(0.5f * feel.topSpeed, {});
  const int toTenth = toHalf + run.TicksTo(0.1f * feel.topSpeed, {});
  CHECK(std::abs(toHalf - feel.toHalf) <= 2);
  CHECK(std::abs(toTenth - feel.toTenth) <= 2);
  run.Tick({}, 100);
  CHECK(run.Speed() < 0.01f);
}

TEST_CASE("steering takes 8 ticks to full lock and turns at any speed") {
  constexpr float FULL_TURN = 0.045f;
  const auto [input, side] = GENERATE(std::pair{CarInput{.left = true}, -1.0f},
                                      std::pair{CarInput{.right = true}, 1.0f});
  Run run(0);
  run.Tick(input, 7);
  CHECK(std::abs(run.State().steering) < 0.03f);
  run.Tick(input);
  CHECK(run.State().steering == side * 0.03f);

  // Right is towards x while the car looks along z.
  const auto heading = [&run] {
    const ace::math::Vector3& nose = run.State().pose.orientation.forward;
    return std::atan2(nose.x, nose.z);
  };
  const float before = heading();
  run.Tick(input, 10);
  CHECK_THAT(heading() - before, WithinRel(10.0f * side * FULL_TURN, 0.02f));
  // It slides sideways too, in a small circle.
  run.Tick(input, 50);
  CHECK_THAT(run.Speed(), WithinAbs(3.2f, 0.2f));

  // Let go, it keeps 0.8 of the steering each tick.
  run.Tick({}, 3);
  CHECK_THAT(run.State().steering, WithinRel(side * 0.03f * 0.512f, 0.001f));
}

TEST_CASE("the flying start speeds up for a moment and then coasts") {
  const int machine = GENERATE(range(0, 8));
  CAPTURE(machine);
  Run run(machine);
  run.Launch();
  CHECK(run.State().lap == 1);
  float fastest = 0.0f;
  int when = 0;
  for (int tick = 1; tick <= 60; ++tick) {
    run.Tick({});
    if (run.Speed() > fastest) {
      fastest = run.Speed();
      when = tick;
    }
  }
  CHECK(std::abs(when - 6) <= 2);
  CHECK_THAT(fastest, WithinRel(56.0f, 0.02f));
  CHECK(run.Speed() < 5.0f);
}

TEST_CASE("the car comes down on the road and says so once") {
  const Course course = ace::tests::StraightCourse();
  CarState state = Car(course, 0.5f, 0, FULL_POWER).State();
  state.place.height = 60.0f;
  state.isInAir = true;
  Car car(state);
  int landings = 0;
  int ticks = 0;
  for (int tick = 1; tick <= 40; ++tick) {
    if (car.Advance(course, {}).hasLanded) {
      ++landings;
      ticks = tick;
    }
  }
  CHECK(landings == 1);
  CHECK(ticks > 3);
  CHECK(ticks < 15);
  CHECK(car.State().place.height == ace::game::DRIVING_HEIGHT);
  CHECK(car.State().airAge == 40 - ticks + 1);
}

TEST_CASE("rails pull the car up as well as down") {
  const Course course = ace::tests::StraightCourse(RoadKind::RAILS);
  const float height = GENERATE(-90.0f, 90.0f);
  CarState state = Car(course, 0.5f, 0, FULL_POWER).State();
  state.place.height = height;
  Car car(state);
  for (int tick = 0; tick < 300; ++tick) {
    car.Advance(course, {});
  }
  CHECK_THAT(car.State().place.height, WithinAbs(20.0f, 12.0f));
  CHECK(car.State().isOnCourse);
}

TEST_CASE("the nose follows the road's slope") {
  Course course = ace::tests::StraightCourse();
  // Uphill, a quarter of a right angle or so.
  for (std::size_t i = 0; i < course.segments.size(); ++i) {
    course.segments.at(i).start.y = 4000.0f * static_cast<float>(i);
    course.segments.at(i).control.y = 4000.0f * (static_cast<float>(i) + 0.5f);
  }
  CarState state = Car(course, 0.5f, 0, FULL_POWER).State();
  const ace::math::Orientation road = state.pose.orientation;
  CHECK(road.forward.y > 0.3f);
  state.pose.orientation = {};
  Car car(state);
  car.Advance(course, {});
  const float afterOne = car.State().pose.orientation.forward.y;
  CHECK(afterOne > 0.05f);
  CHECK(afterOne < 0.2f);
  for (int tick = 0; tick < 60; ++tick) {
    car.Advance(course, {});
  }
  CHECK_THAT(car.State().pose.orientation.forward.y,
             WithinAbs(road.forward.y, 0.001f));
}

TEST_CASE("laps count at the start, forwards and backwards") {
  const Course course = ace::tests::StraightCourse();
  // Just before the end of the last segment.
  CarState state = Car(course, 2.999f, 0, FULL_POWER).State();
  state.velocity = {.z = 60.0f};
  Car car(state);
  CarEvents events = car.Advance(course, {});
  CHECK(car.State().lap == 1);
  CHECK(car.State().place.segment == 0);
  // The race only starts there.
  CHECK(!events.hasFinishedLap);

  state = car.State();
  state.velocity = {.z = -60.0f};
  car = Car(state);
  car.Advance(course, {});
  CHECK(car.State().lap == 0);
  CHECK(car.State().place.segment == 2);
  // It never goes below 0.
  state = car.State();
  state.place = {.lane = 3, .across = 0.5f, .height = 20.0f};
  car = Car(state);
  car.Advance(course, {});
  CHECK(car.State().lap == 0);

  state.lap = 1;
  state.place = {.segment = 2, .along = 0.999f, .lane = 3, .across = 0.5f};
  state.velocity = {.z = 60.0f};
  car = Car(state);
  events = car.Advance(course, {});
  CHECK(events.hasFinishedLap);
  CHECK(car.State().lap == 2);
}

TEST_CASE("off the course the car falls and tumbles to the ground") {
  const Course course = ace::tests::StraightCourse();
  CarState state = Car(course, 0.5f, 0, FULL_POWER).State();
  state.isOnCourse = false;
  state.velocity = {.z = 40.0f};
  Car car(state);
  int ticks = 0;
  float lowest = state.pose.position.y;
  while (!car.Fall()) {
    REQUIRE(ticks < 200);
    CHECK(car.State().pose.position.y < lowest);
    lowest = car.State().pose.position.y;
    ++ticks;
  }
  // 1,000 down, at no more than 30 a tick.
  CHECK(ticks > 35);
  CHECK(car.State().pose.position.y == 0.0f);
  CHECK(car.State().pose.orientation.up.y < 0.9f);
  // There it stays.
  const CarState before = car.State();
  CHECK(car.Fall());
  CHECK(car.State() == before);
}

TEST_CASE("a car that drives itself settles at 45.8 units a tick") {
  // Whatever its machine: it pushes toward a point ahead, not with thrust.
  const int machine = GENERATE(range(0, ace::game::MACHINES));
  const Course course = ace::tests::StraightCourse();
  CarState state = Car(course, 0.0f, machine, FULL_POWER).State();
  state.drivesItself = true;
  Car car(state);
  float speed = 0.0f;
  for (int tick = 0; tick < 150; ++tick) {
    const ace::math::Vector3 before = car.State().pose.position;
    car.Advance(course, {});
    speed = Length(car.State().pose.position - before);
  }
  // 1.65 x (1 / 0.3) / 0.12 = 45.83.
  CHECK_THAT(speed, WithinRel(45.83f, 0.001f));
  CHECK(car.State().thrust == 3.0f);
  CHECK(car.State().machine == machine);
  CHECK_THAT(car.State().place.across, WithinAbs(0.5f, 0.001f));
}

TEST_CASE("a car that drives itself keeps to the road, lap after lap") {
  // Over the hump of a tight ring too, which throws a driven car off.
  const bool isWide = GENERATE(false, true);
  const Course course =
      isWide ? ace::tests::WideRing() : ace::tests::RingCourse();
  CarState state = Car(course, 0.5f, 7, FULL_POWER).State();
  state.drivesItself = true;
  Car car(state);
  int hits = 0;
  for (int tick = 0; car.State().lap < 3; ++tick) {
    REQUIRE(tick < 3000);
    hits += car.Advance(course, {}).hit == WallHit::NONE ? 0 : 1;
    REQUIRE(car.State().isOnCourse);
    REQUIRE(car.State().isBetweenWalls);
    REQUIRE(car.State().hasRoad);
  }
  CHECK(hits == 0);
}

TEST_CASE("the keys make a car that drives itself lean, not leave its way") {
  const Course course = ace::tests::StraightCourse();
  CarState state = Car(course, 0.0f, 7, FULL_POWER).State();
  state.drivesItself = true;
  Car alone(state);
  Car steered(state);
  for (int tick = 0; tick < 100; ++tick) {
    alone.Advance(course, {});
    steered.Advance(course, {.button = true, .left = true});
  }
  CHECK(alone.State().steering == 0.0f);
  CHECK(steered.State().steering < -0.02f);
  CHECK(steered.State().thrust == 3.0f);
  CHECK_THAT(steered.State().place.across,
             WithinAbs(alone.State().place.across, 0.001f));
  CHECK_THAT(steered.State().place.along,
             WithinAbs(alone.State().place.along, 0.0001f));
}

TEST_CASE("the player takes the wheel of a car that drives itself") {
  const Course course = ace::tests::StraightCourse();
  CarState state = Car(course, 0.0f, 7, FULL_POWER).State();
  state.drivesItself = true;
  Car car(state);
  car.TakeWheel(2);
  CHECK(!car.State().drivesItself);
  CHECK(car.State().machine == 2);
  car.Advance(course, {});
  // No longer pushed at 3.0: no button, no thrust.
  CHECK(car.State().thrust == 0.0f);
}

namespace {

  // A car on the straight, at this place along it, going so fast toward z.
  Car OnStraight(const Course& course, float along, float speed,
                 bool drivesItself = false) {
    CarState state = Car(course, 0.0f, 0, FULL_POWER).State();
    state.place.along = along;
    state.pose.position = ace::game::PositionInWorld(course, state.place);
    state.velocity = {.z = speed};
    state.drivesItself = drivesItself;
    return Car(state);
  }

  // How far apart two cars are in the world.
  float Apart(const Car& one, const Car& other) {
    return Length(other.State().pose.position - one.State().pose.position);
  }

}  // namespace

TEST_CASE("another car closer than 40 units pushes the car back and off") {
  const Course course = ace::tests::StraightCourse();
  // The straight's segments are 10,000 long.
  Car car = OnStraight(course, 0.5f, 40.0f);
  const Car other = OnStraight(course, 0.5f + 30.0f / 10'000.0f, 27.0f);
  const CarState before = other.State();
  const auto maybe = car.PushedBy(course, other);
  REQUIRE(maybe.has_value());
  const Bump bump = maybe.value_or(Bump{});
  CHECK_THAT(bump.distance, WithinAbs(30.0f, 0.01f));
  CHECK_THAT(bump.push.z, WithinAbs(-10.0f, 0.01f));
  // 1.9 x 27 - 40.
  CHECK_THAT(car.State().velocity.z, WithinAbs(11.3f, 0.0001f));
  CHECK_THAT(car.State().power, WithinAbs(99.4f, 0.0001f));
  CHECK_THAT(Apart(car, other), WithinAbs(40.0f, 0.01f));
  // The other one goes on as it was.
  CHECK(other.State() == before);
  // Now they are 40 apart: no more.
  const CarState after = car.State();
  CHECK(!car.PushedBy(course, other).has_value());
  CHECK(car.State() == after);
}

TEST_CASE("a car that drives itself loses no power in a bump") {
  const Course course = ace::tests::StraightCourse();
  Car car = OnStraight(course, 0.5f, 40.0f, true);
  const Car other = OnStraight(course, 0.5f + 20.0f / 10'000.0f, 27.0f);
  REQUIRE(car.PushedBy(course, other).has_value());
  CHECK(car.State().power == FULL_POWER);
}

TEST_CASE("two cars push in turn, the second where the first left it") {
  const Course course = ace::tests::StraightCourse();
  Car car = OnStraight(course, 0.5f, 40.0f);
  // One 30 ahead, one 30 behind.
  const Car ahead = OnStraight(course, 0.5f + 30.0f / 10'000.0f, 27.0f);
  const Car behind = OnStraight(course, 0.5f - 30.0f / 10'000.0f, 27.0f);
  REQUIRE(car.PushedBy(course, ahead).has_value());
  // Pushed back 10, so 20 from the one behind, which pushes it 20 ahead.
  const auto maybe = car.PushedBy(course, behind);
  REQUIRE(maybe.has_value());
  const Bump second = maybe.value_or(Bump{});
  CHECK_THAT(second.distance, WithinAbs(20.0f, 0.01f));
  CHECK_THAT(second.push.z, WithinAbs(20.0f, 0.01f));
  CHECK_THAT(Apart(car, behind), WithinAbs(40.0f, 0.01f));
  // 1.9 x 27 - (1.9 x 27 - 40), and 0.6 of the power each time.
  CHECK_THAT(car.State().velocity.z, WithinAbs(40.0f, 0.0001f));
  CHECK_THAT(car.State().power, WithinAbs(98.8f, 0.0001f));
}

TEST_CASE("cars exactly 40 apart don't bump") {
  const Course course = ace::tests::StraightCourse();
  Car car = OnStraight(course, 0.5f, 40.0f);
  CarState other = car.State();
  other.pose.position.z += 40.0f;
  CHECK(!car.PushedBy(course, Car(other)).has_value());
  other.pose.position.z -= 0.1f;
  CHECK(car.PushedBy(course, Car(other)).has_value());
}

TEST_CASE("cars on the very same spot don't bump") {
  // The original divides by nothing there.
  const Course course = ace::tests::StraightCourse();
  Car car = OnStraight(course, 0.5f, 40.0f);
  const CarState before = car.State();
  CHECK(!car.PushedBy(course, Car(before)).has_value());
  CHECK(car.State() == before);
}
