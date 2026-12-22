#pragma once

#include "game/course/Course.hpp"

#include <string>
#include <string_view>

namespace ace::assets {

  // A course as a text file a person can read: one thing per line, a
  // keyword and its values. Every number reads back exactly as it was.
  std::string WriteCourse(const game::Course& course);

  // Reads what WriteCourse wrote. Throws DataError with the file's name and
  // the line when something is wrong.
  game::Course ReadCourse(std::string_view text, std::string_view fileName);

  // The course's file inside the data folder; both count from 0.
  std::string CourseFileName(int stage, int course);

}  // namespace ace::assets
