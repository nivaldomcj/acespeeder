#pragma once

#include "game/base/Controls.hpp"
#include "game/car/Car.hpp"
#include "game/car/CarState.hpp"
#include "game/course/Course.hpp"
#include "game/screens/RaceScreen.hpp"

namespace ace::tests {

  // Drives the game's own courses: every few ticks it tries on a copy of the
  // car what steering to each side, or not, would lead to.
  class Scout {
  public:
    // every: how many ticks it keeps to a choice; another number is another
    // line through the same course.
    explicit Scout(const game::Course& course, int every = 4)
        : course(&course), every(every) {}

    game::ControlSet operator()(const game::RaceScreen& race, int tick) {
      if (tick % every == 0) {
        Choose(race.PlayersCar());
      }
      game::ControlSet held{game::Control::BUTTON};
      if (best.left) {
        held.Add(game::Control::LEFT);
      }
      if (best.right) {
        held.Add(game::Control::RIGHT);
      }
      return held;
    }

  private:
    void Choose(const game::Car& car) {
      float most = -1.0e9f;
      for (const game::CarInput& input : {
               game::CarInput{.button = true},
               game::CarInput{.button = true, .left = true},
               game::CarInput{.button = true, .right = true},
           }) {
        if (const float worth = Worth(car, input); worth > most) {
          most = worth;
          best = input;
        }
      }
    }

    // How far the car comes this way, less what it costs: power, and being
    // away from the middle.
    [[nodiscard]] float Worth(game::Car car,
                              const game::CarInput& input) const {
      constexpr int STEER = 6;
      constexpr int STRAIGHT = 18;
      constexpr float LOST = 1000.0f;
      // Across its lane, from 0 to 1.
      constexpr float MIDDLE = 0.5f;
      const auto segments = static_cast<float>(course->segments.size());
      const auto progress = [&] {
        const game::CarState& state = car.State();
        return static_cast<float>(state.lap) * segments +
               static_cast<float>(state.place.segment) + state.place.along;
      };
      const float power = car.State().power;
      for (int tick = 0; tick < STEER + STRAIGHT; ++tick) {
        car.Advance(*course,
                    tick < STEER ? input : game::CarInput{.button = true});
      }
      const game::CarState& state = car.State();
      const float off = state.place.across - MIDDLE;
      return progress() - (power - state.power) * 0.1f - off * off -
             (state.isOnCourse ? 0.0f : LOST);
    }

    const game::Course* course;
    int every;
    game::CarInput best;
  };

}  // namespace ace::tests
