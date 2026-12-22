#pragma once

#include "game/base/Fingerprint.hpp"
#include "game/base/Random.hpp"
#include "game/course/RaceSetup.hpp"
#include "game/player/SaveData.hpp"

namespace ace::game {

  // What the game shows while the menu is left alone: another course and
  // machine each time, every other time as a replay. The remix's courses take
  // their turns too, where it is there. Where each game's courses go on is
  // kept in the save. Original: 0x422b11, and 0x422135 in the remix.
  class AttractMode {
  public:
    struct Turn {
      // A replay, or else the course demo.
      bool isReplay = false;
      CourseNumber course;
      int machine = 0;
    };

    // replays: the courses that have one; stages: how many there are.
    Turn Next(Random& random, const CourseSet& replays, SaveData& save,
              int stages);

    void AddTo(Fingerprint& fingerprint) const;

  private:
    int turns = 0;
  };

}  // namespace ace::game
