#pragma once

#include "game/Fingerprint.hpp"
#include "game/RaceSetup.hpp"
#include "game/Random.hpp"
#include "game/SaveData.hpp"

namespace ace::game {

  // What the game shows while the menu is left alone: another course and
  // machine each time, every other time as a replay. Where it goes next is
  // kept in the save. Original: 0x422b11.
  class AttractMode {
  public:
    struct Turn {
      // A replay, or else the course demo.
      bool isReplay = false;
      CourseNumber course;
      int machine = 0;
    };

    // replays: the courses that have one.
    Turn Next(Random& random, const CourseSet& replays, SaveData& save);

    void AddTo(Fingerprint& fingerprint) const;

  private:
    int turns = 0;
  };

}  // namespace ace::game
