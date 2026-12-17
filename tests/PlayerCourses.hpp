#pragma once

#include "PlayerFiles.hpp"
#include "assets/extractor/CourseReader.hpp"
#include "game/Course.hpp"

#include <cstdint>
#include <vector>

namespace ace::tests {

  // The game's 36 courses, stage by stage, from the player's copy. The test
  // is skipped without it.
  inline std::vector<game::Course> PlayerCourses() {
    const std::vector<std::uint8_t> program =
        GameFiles("_window.exe").begin()->second;
    const assets::extractor::CourseReader reader(program);
    std::vector<game::Course> courses;
    for (int stage = 0; stage < game::STAGES; ++stage) {
      for (int course = 0; course < game::COURSES_PER_STAGE; ++course) {
        courses.push_back(reader.Read(stage, course));
      }
    }
    return courses;
  }

}  // namespace ace::tests
