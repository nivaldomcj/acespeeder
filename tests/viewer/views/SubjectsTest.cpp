#include "PlayerFiles.hpp"
#include "assets/files/Files.hpp"
#include "viewer/views/Subjects.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>
#include <vector>

using ace::viewer::IsFound;

TEST_CASE("the viewer lists the courses and models there are") {
  const ace::tests::TemporaryFolder data("subjects");
  std::filesystem::create_directories(data.Path() / "models");
  std::filesystem::create_directories(data.Path() / "courses");
  for (const char* const file : {
           "models/ring.x",
           "models/build1.x",
           "models/.DS_Store",
           "courses/7-2.txt",
           "courses/2-1.txt",
           "courses/1-6.txt",
           // A stage of the remix has no fifth.
           "courses/7-5.txt",
       }) {
    ace::assets::WriteFile(data.Path() / file, "made up");
  }
  const ace::viewer::Subjects subjects = ace::viewer::SubjectsIn(data.Path());
  CHECK(subjects.models == std::vector<std::string>{"build1.x", "ring.x"});
  CHECK(subjects.courses == std::vector<std::string>{"1-6", "2-1", "7-2"});
}

TEST_CASE("a search finds the names that have all of its words") {
  CHECK(IsFound("machine1.x", ""));
  CHECK(IsFound("machine1.x", "mach"));
  CHECK(IsFound("machine1.x", "MACH"));
  CHECK(IsFound("machine1.x", "1 machine"));
  CHECK(IsFound("machine1.x", " 1  "));
  CHECK(IsFound("3-1", "3-"));
  CHECK_FALSE(IsFound("machine1.x", "machine 2"));
  CHECK_FALSE(IsFound("ring.x", "rings"));
  CHECK_FALSE(IsFound("1-3", "3-"));
}
