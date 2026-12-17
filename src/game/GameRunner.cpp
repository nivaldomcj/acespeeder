#include "game/GameRunner.hpp"

#include "game/Ticks.hpp"

namespace ace::game {

  GameRunner::GameRunner() : timestep(TICK_LENGTH, MAX_TICKS_PER_FRAME) {}

  bool GameRunner::Advance(Game& game, std::chrono::nanoseconds time,
                           const TakeControls& takeControls,
                           const LoadCourse& loadCourse) {
    const int count = timestep.Advance(time);
    for (int i = 0; i < count; ++i) {
      game.Advance(takeControls());
      if (const auto number = game.NeededCourse()) {
        game.GiveCourse(loadCourse(*number));
        Reset();
        return true;
      }
    }
    return false;
  }

  float GameRunner::Fraction() const {
    return timestep.Fraction();
  }

  void GameRunner::Reset() {
    timestep.Reset();
  }

}  // namespace ace::game
