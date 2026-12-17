#pragma once

#include "game/Fingerprint.hpp"
#include "game/RaceSetup.hpp"
#include "game/Random.hpp"

namespace ace::game {

  // What the game shows while the menu is left alone: another course and
  // machine each time, every other time as a replay. Original: 0x422b11.
  class AttractMode {
  public:
    struct Turn {
      // A replay, or else the course demo.
      bool isReplay = false;
      CourseNumber course;
      int machine = 0;
    };

    // replays: the courses that have one.
    Turn Next(Random& random, const CourseSet& replays);

    void AddTo(Fingerprint& fingerprint) const;

  private:
    int course = 0;
    int machine = 0;
    int turns = 0;
  };

}  // namespace ace::game
