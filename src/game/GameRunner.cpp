#include "game/GameRunner.hpp"

#include "game/base/Ticks.hpp"

namespace ace::game {

  GameRunner::GameRunner() : timestep(TICK_LENGTH, MAX_TICKS_PER_FRAME) {}

  bool GameRunner::Advance(Game& game, std::chrono::nanoseconds time,
                           const TakeControls& takeControls,
                           const LoadCourse& loadCourse,
                           const LoadReplay& loadReplay,
                           const TickDone& tickDone) {
    const int count = timestep.Advance(time);
    for (int i = 0; i < count; ++i) {
      game.Advance(takeControls());
      if (tickDone) {
        tickDone();
      }
      bool hasLoaded = false;
      if (const auto number = game.NeededReplay()) {
        game.GiveReplay(loadReplay(*number));
        hasLoaded = true;
      }
      if (const auto number = game.NeededCourse()) {
        game.GiveCourse(loadCourse(*number));
        hasLoaded = true;
      }
      if (hasLoaded) {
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
