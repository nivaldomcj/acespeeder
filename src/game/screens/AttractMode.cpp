#include "game/screens/AttractMode.hpp"

#include <cstddef>

namespace ace::game {

  namespace {

    // The remix's courses, counted without the places its stages leave free.
    CourseNumber RemixCourseAt(int number) {
      return {
          .stage = STAGES + number / REMIX_COURSES_PER_STAGE,
          .course = number % REMIX_COURSES_PER_STAGE,
      };
    }

  }  // namespace

  AttractMode::Turn AttractMode::Next(Random& random, const CourseSet& replays,
                                      SaveData& save, int stages) {
    // A quarter of both games' courses are the remix's.
    constexpr int ONE_IN = (COURSES + REMIX_COURSES) / REMIX_COURSES;
    const bool isRemix = stages > STAGES && random.Below(ONE_IN) == 0;
    const CourseNumber course = isRemix ? RemixCourseAt(save.attractRemixCourse)
                                        : CourseNumber::At(save.attractCourse);
    int& machine = save.attractMachine;
    const bool hasReplay =
        replays.test(static_cast<std::size_t>(course.Index()));
    const Turn turn{
        .isReplay = turns % 2 == 1 && hasReplay,
        .course = course,
        .machine = machine,
    };
    machine = (machine + 1 + random.Below(3)) % MACHINES;
    if (isRemix) {
      save.attractRemixCourse =
          (save.attractRemixCourse + 1 + random.Below(3)) % REMIX_COURSES;
    } else {
      save.attractCourse = (save.attractCourse + 1 + random.Below(4)) % COURSES;
    }
    ++turns;
    return turn;
  }

  void AttractMode::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(turns);
  }

}  // namespace ace::game
