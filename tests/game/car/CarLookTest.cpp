#include "game/MadeCourse.hpp"
#include "game/car/Car.hpp"
#include "game/car/CarLook.hpp"
#include "game/car/Walls.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <cstddef>
#include <optional>

using ace::game::Car;
using ace::game::CarLook;
using ace::game::CarState;
using ace::game::Course;
using ace::game::FULL_POWER;
using ace::game::RoadKind;
using ace::math::Pose;
using Catch::Matchers::WithinAbs;

namespace {

  constexpr CarLook::Chance MOST{.bob = 1.0f, .right = 1.0f, .forward = 1.0f};

  CarState Standing(const Course& course) {
    return Car(course, 0.5f, 0, FULL_POWER).State();
  }

  // The shadow's pose, or none of any use.
  Pose Found(const std::optional<Pose>& shadow) {
    CHECK(shadow.has_value());
    return shadow.value_or(Pose{});
  }

}  // namespace

TEST_CASE("the machine leans and points into its turn") {
  const Course course = ace::tests::StraightCourse();
  const float side = GENERATE(-1.0f, 1.0f);
  CarState car = Standing(course);
  car.steering = side * 0.03f;
  const auto poses = CarLook::PosesOf(course, car, 0.0, {});
  const auto& look = poses.machine.orientation;
  // The inner side goes down.
  CHECK_THAT(look.right.y,
             WithinAbs(-side * std::sin(0.24f) * std::cos(0.075f), 1e-5f));
  CHECK_THAT(look.forward.x, WithinAbs(side * std::sin(0.075f), 0.003f));
  // The shadow turns with it and stays flat.
  const Pose shadow = Found(poses.shadow);
  CHECK_THAT(shadow.orientation.up.y, WithinAbs(1.0f, 1e-6f));
  CHECK(shadow.orientation.forward.x * side > 0.05f);
}

TEST_CASE("the machine dips for 10 ticks after landing") {
  const Course course = ace::tests::StraightCourse();
  CarState car = Standing(course);
  const auto heightAt = [&](int age) {
    car.airAge = age;
    const auto poses = CarLook::PosesOf(course, car, 0.0, {});
    return poses.machine.position.y - car.pose.position.y;
  };
  CHECK_THAT(heightAt(5), WithinAbs(-2.0f, 0.001f));
  CHECK_THAT(heightAt(9), WithinAbs(-2.0f * std::sin(9.0f * 0.314f), 0.001f));
  CHECK(heightAt(10) == 0.0f);
  // Not while it is still in the air.
  car.isInAir = true;
  CHECK(heightAt(5) == 0.0f);
}

TEST_CASE("a hit shakes the machine less and less for 15 ticks") {
  const Course course = ace::tests::StraightCourse();
  CarState car = Standing(course);
  float before = 1.5f;
  for (int age = 1; age < 15; ++age) {
    car.hitAge = age;
    const auto poses = CarLook::PosesOf(course, car, 0.0, MOST);
    const float shaken = poses.machine.position.x - car.pose.position.x;
    CHECK(shaken > 0.0f);
    CHECK(shaken < before);
    CHECK_THAT(Found(poses.shadow).position.x - car.pose.position.x,
               WithinAbs(shaken, 1e-4f));
    before = shaken;
  }
  car.hitAge = 15;
  const auto poses = CarLook::PosesOf(course, car, 0.0, MOST);
  CHECK(poses.machine.position.x == car.pose.position.x);
}

TEST_CASE("the shadow stays on the road while the machine flies") {
  Course course = ace::tests::StraightCourse();
  CarState car = Standing(course);
  car.isInAir = true;
  car.place.height = 150.0f;
  car.place.across = 0.7f;
  const auto shadowOf = [&] {
    return CarLook::PosesOf(course, car, 0.0, {}).shadow;
  };
  const Pose shadow = Found(shadowOf());
  CHECK_THAT(shadow.position.y, WithinAbs(1018.0f, 0.001f));
  CHECK_THAT(shadow.position.x, WithinAbs(60.0f, 0.001f));

  // Not beside the road, below it, or where there is none.
  car.place.across = 0.99f;
  CHECK(!shadowOf().has_value());
  car.place.across = 0.5f;
  car.place.height = 5.0f;
  CHECK(!shadowOf().has_value());
  car.place.height = 50.0f;
  ace::tests::SetKind(course.segments.front(), RoadKind::GAP);
  CHECK(!shadowOf().has_value());
}

TEST_CASE("the shadow is never drawn between two roads") {
  Course course = ace::tests::StraightCourse();
  // From the second segment on, the road lies 200 lower.
  for (std::size_t i = 1; i < course.segments.size(); ++i) {
    for (float& y : course.segments.at(i).startSection.y) {
      y -= 200.0f;
    }
    course.segments.at(i).endSection = course.segments.at(i).startSection;
  }
  Car car(course, 0.95f, 0, FULL_POWER);
  car.Launch(course);
  CarLook look(course, car);
  int ticks = 0;
  while (car.State().place.segment == 0) {
    REQUIRE(++ticks < 100);
    car.Advance(course, {.button = true});
    look.Advance(course, car, ticks);
    // It moves on with the car everywhere else.
    if (car.State().place.segment == 0) {
      CHECK(Found(look.At(0.0f).shadow).position.z <
            Found(look.At(1.0f).shadow).position.z);
    }
  }
  CHECK_THAT(Found(look.At(0.5f).shadow).position.y, WithinAbs(818.0f, 0.01f));
  // The machine itself only flies on.
  CHECK(look.At(0.5f).machine.position.y > 1000.0f);
}

TEST_CASE("pictures between two ticks show the machine on its way") {
  const Course course = ace::tests::StraightCourse();
  Car car(course, 0.5f, 0, FULL_POWER);
  car.Launch(course);
  CarLook look(course, car);
  car.Advance(course, {.button = true});
  look.Advance(course, car, 1);
  const float from = look.At(0.0f).machine.position.z;
  const float to = look.At(1.0f).machine.position.z;
  CHECK(to - from > 40.0f);
  CHECK_THAT(look.At(0.5f).machine.position.z,
             WithinAbs(0.5f * (from + to), 0.01f));
  CHECK_THAT(Found(look.At(0.5f).shadow).position.z,
             WithinAbs(0.5f * (from + to), 1.0f));
  CHECK(look.At(1.0f).push == car.Push());

  // Falling, it has no shadow and tumbles as it is.
  CarState falling = car.State();
  falling.isOnCourse = false;
  Car fallen(falling);
  fallen.Fall();
  look.Fall(fallen);
  CHECK(look.At(1.0f).machine == fallen.State().pose);
  CHECK(!look.At(1.0f).shadow.has_value());
}
