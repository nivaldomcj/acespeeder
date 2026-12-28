#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ace::viewer {

  // Everything in the game's data folder that the viewer can show, by the
  // names its command line takes.
  struct Subjects {
    // Stage and number, as in 1-1; the remix's stages are 7 to 9.
    std::vector<std::string> courses;
    // The files' names.
    std::vector<std::string> models;
  };

  // Throws DataError when there is no folder with models.
  Subjects SubjectsIn(const std::filesystem::path& data);

  // Whether a name has every word of the search in it. Upper and lower case
  // are the same.
  bool IsFound(std::string_view name, std::string_view search);

}  // namespace ace::viewer
