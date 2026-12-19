#pragma once

#include "MadeCourse.hpp"
#include "game/Car.hpp"
#include "game/CarState.hpp"
#include "game/Course.hpp"
#include "game/RaceSetup.hpp"
#include "math/Vector3.hpp"

#include <catch2/catch_test_macros.hpp>

namespace ace::tests {

  // A car on the long straight, and how fast it goes.
  class StraightRun {
  public:
    explicit StraightRun(int machine)
        : course(StraightCourse()),
          car(course, 0.0f, machine, game::FULL_POWER) {}

    void Tick(const game::CarInput& input, int count = 1) {
      for (int i = 0; i < count; ++i) {
        const math::Vector3 before = car.State().pose.position;
        const int segment = car.State().place.segment;
        car.Advance(course, input);
        // The straight's end is its start, somewhere else.
        if (car.State().place.segment >= segment) {
          speed = Length(car.State().pose.position - before);
        }
      }
    }

    // How many ticks it takes until the speed is past this one.
    int TicksTo(float wanted, const game::CarInput& input) {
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

    [[nodiscard]] const game::CarState& State() const {
      return car.State();
    }

    void Launch() {
      car.Launch(course);
    }

  private:
    game::Course course;
    game::Car car;
    float speed = 0.0f;
  };

}  // namespace ace::tests
