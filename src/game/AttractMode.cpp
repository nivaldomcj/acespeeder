#include "game/AttractMode.hpp"

#include <cstddef>

namespace ace::game {

  AttractMode::Turn AttractMode::Next(Random& random, const CourseSet& replays,
                                      SaveData& save) {
    int& course = save.attractCourse;
    int& machine = save.attractMachine;
    const bool hasReplay = replays.test(static_cast<std::size_t>(course));
    const Turn turn{
        .isReplay = turns % 2 == 1 && hasReplay,
        .course = CourseNumber::At(course),
        .machine = machine,
    };
    machine = (machine + 1 + random.Below(3)) % MACHINES;
    course = (course + 1 + random.Below(4)) % COURSES;
    ++turns;
    return turn;
  }

  void AttractMode::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(turns);
  }

}  // namespace ace::game
