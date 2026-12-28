#include "viewer/views/Subjects.hpp"

#include "assets/files/Files.hpp"
#include "assets/formats/CourseFile.hpp"
#include "game/course/RaceSetup.hpp"

#include <algorithm>
#include <format>

namespace ace::viewer {

  namespace {

    // The names have no other letters than A to Z.
    char Lower(char c) {
      return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }

    bool Has(std::string_view name, std::string_view word) {
      return !std::ranges::search(name, word, {}, Lower, Lower).empty() ||
             word.empty();
    }

  }  // namespace

  Subjects SubjectsIn(const std::filesystem::path& data) {
    Subjects subjects;
    for (int place = 0; place < game::COURSE_PLACES; ++place) {
      const auto [stage, course] = game::CourseNumber::At(place);
      if (course < game::CoursesIn(stage) &&
          assets::Exists(data / assets::CourseFileName(stage, course))) {
        subjects.courses.push_back(std::format("{}-{}", stage + 1, course + 1));
      }
    }
    for (const std::filesystem::path& file : assets::FilesIn(data / "models")) {
      // Not what a system leaves in folders, like macOS's .DS_Store.
      if (file.extension() == ".x") {
        subjects.models.push_back(file.filename().string());
      }
    }
    std::ranges::sort(subjects.models);
    return subjects;
  }

  bool IsFound(std::string_view name, std::string_view search) {
    for (;;) {
      const std::size_t end = std::min(search.find(' '), search.size());
      if (!Has(name, search.substr(0, end))) {
        return false;
      }
      if (end == search.size()) {
        return true;
      }
      search.remove_prefix(end + 1);
    }
  }

}  // namespace ace::viewer
