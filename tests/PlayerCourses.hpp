#pragma once

#include "PlayerFiles.hpp"
#include "assets/extractor/program/CourseReader.hpp"
#include "assets/extractor/program/Edition.hpp"
#include "game/course/Course.hpp"
#include "game/course/RaceSetup.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>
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

  // The remix's 12, for a player who has it too. The test is skipped without
  // the player's copy of it.
  inline std::vector<game::Course> RemixCourses() {
    const std::vector<std::uint8_t> program =
        GameFiles("_window.exe", REMIX_INSTALLER).begin()->second;
    const assets::extractor::CourseReader reader(
        program, assets::extractor::Edition::REMIX);
    std::vector<game::Course> courses;
    for (int stage = 0; stage < game::REMIX_STAGES; ++stage) {
      for (int course = 0; course < game::REMIX_COURSES_PER_STAGE; ++course) {
        courses.push_back(reader.Read(stage, course));
      }
    }
    return courses;
  }

  // Both games' courses, each at its number's index; the places no course has
  // are empty.
  inline std::vector<game::Course> AllCourses() {
    std::vector<game::Course> courses = PlayerCourses();
    courses.resize(game::COURSE_PLACES);
    game::CourseNumber number{.stage = game::STAGES};
    for (game::Course& course : RemixCourses()) {
      courses.at(static_cast<std::size_t>(number.Index())) = std::move(course);
      if (++number.course == game::CoursesIn(number.stage)) {
        number = {.stage = number.stage + 1};
      }
    }
    return courses;
  }

}  // namespace ace::tests
