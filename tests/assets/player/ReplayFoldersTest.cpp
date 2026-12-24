#include "PlayerFiles.hpp"
#include "assets/files/DataError.hpp"
#include "assets/files/Files.hpp"
#include "assets/player/ReplayFile.hpp"
#include "assets/player/ReplayFolders.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <filesystem>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

using ace::assets::DataError;
using ace::assets::ReplayFolders;
using ace::assets::WriteFile;
using ace::assets::WriteReplay;
using ace::game::CourseNumber;
using ace::game::CourseSet;
using ace::game::Replay;

namespace {

  // The shipped replays and the player's, in folders of their own, and what
  // was reported.
  struct Folders {
    ace::tests::TemporaryFolder shipped{"shipped"};
    ace::tests::TemporaryFolder players{"players"};
    ReplayFolders replays{shipped.Path(), players.Path()};
    std::vector<std::string> reports;

    std::optional<Replay> Load(const CourseNumber& number) {
      return replays.Load(number, [this](const DataError& error) {
        reports.emplace_back(error.what());
      });
    }
  };

  constexpr CourseNumber SECOND{.course = 1};
  constexpr CourseNumber LAST{.stage = 5, .course = 5};

  Replay Made(int machine) {
    return {
        .machine = machine,
        .seconds = 0.033,
        .ticks = {{.button = true}, {.left = true}},
    };
  }

}  // namespace

TEST_CASE("the player's replay is played, and the shipped one stays") {
  Folders folders;
  WriteFile(folders.shipped.Path() / "replay_1_2.dat", WriteReplay(Made(1)));
  CHECK(folders.Load(SECOND) == Made(1));
  folders.replays.Store(SECOND, Made(2));
  folders.replays.Store(LAST, Made(3));
  CHECK(folders.Load(SECOND) == Made(2));
  CHECK(folders.Load(LAST) == Made(3));
  // A later one takes its place, and nothing is left beside them.
  folders.replays.Store(SECOND, Made(4));
  CHECK(folders.Load(SECOND) == Made(4));
  CHECK(
      std::distance(std::filesystem::directory_iterator(folders.players.Path()),
                    std::filesystem::directory_iterator{}) == 2);
  CHECK(std::filesystem::exists(folders.players.Path() / "replay_6_6.dat"));
  // Without the player's, the shipped one is back.
  std::filesystem::remove(folders.players.Path() / "replay_1_2.dat");
  CHECK(folders.Load(SECOND) == Made(1));
  CHECK(folders.reports.empty());
}

TEST_CASE("the courses with a replay are found in both folders") {
  const Folders folders;
  CHECK(folders.replays.Find().none());
  WriteFile(folders.shipped.Path() / "replay_1_2.dat", WriteReplay(Made(1)));
  folders.replays.Store(SECOND, Made(2));
  folders.replays.Store(LAST, Made(3));
  CHECK(folders.replays.Find() == CourseSet{}.set(1).set(35));
}

TEST_CASE("a damaged replay of the player's gives way to the shipped one") {
  Folders folders;
  WriteFile(folders.players.Path() / "replay_1_2.dat", "9\n1.0\n0\n");
  CHECK(!folders.Load(SECOND).has_value());
  REQUIRE(folders.reports.size() == 1);
  CHECK(folders.reports.front().find("replay_1_2.dat, line 1") !=
        std::string::npos);
  WriteFile(folders.shipped.Path() / "replay_1_2.dat", WriteReplay(Made(1)));
  CHECK(folders.Load(SECOND) == Made(1));
  CHECK(folders.reports.size() == 2);
  // One that isn't there is nothing to report.
  CHECK(!folders.Load(LAST).has_value());
  CHECK(folders.reports.size() == 2);
}

TEST_CASE("a replay that can't be written leaves the old one") {
  Folders folders;
  folders.replays.Store(SECOND, Made(1));
  // A folder stands where the new file would be written.
  std::filesystem::create_directory(folders.players.Path() /
                                    "replay_1_2.dat.new");
  CHECK_THROWS_AS(folders.replays.Store(SECOND, Made(2)), DataError);
  CHECK(folders.Load(SECOND) == Made(1));
}

TEST_CASE("without a folder of the player's the shipped ones still play") {
  const ace::tests::TemporaryFolder shipped("shipped");
  WriteFile(shipped.Path() / "replay_1_2.dat", WriteReplay(Made(1)));
  const ReplayFolders replays(shipped.Path(), std::nullopt);
  CHECK(replays.Find() == CourseSet{}.set(1));
  CHECK(replays.Load(SECOND, [](const DataError&) {}) == Made(1));
  CHECK_THROWS_AS(replays.Store(SECOND, Made(2)), DataError);
}

TEST_CASE("the remix's replays have the names it gives them") {
  Folders folders;
  CHECK(ReplayFolders::NameOf({.stage = 6}) == "replay_remix_1_1.dat");
  CHECK(ReplayFolders::NameOf({.stage = 8, .course = 3}) ==
        "replay_remix_3_4.dat");
  // No course of the original's: seventh stages are the remix's.
  WriteFile(folders.shipped.Path() / "replay_7_1.dat", WriteReplay(Made(1)));
  // Nor one of its: its stages have four.
  WriteFile(folders.shipped.Path() / "replay_remix_1_5.dat",
            WriteReplay(Made(1)));
  CHECK(folders.replays.Find().none());
  WriteFile(folders.shipped.Path() / "replay_remix_2_1.dat",
            WriteReplay(Made(5)));
  const CourseNumber course{.stage = 7};
  CHECK(folders.replays.Find() ==
        CourseSet{}.set(static_cast<std::size_t>(course.Index())));
  CHECK(folders.Load(course) == Made(5));
  folders.replays.Store(course, Made(6));
  CHECK(folders.Load(course) == Made(6));
  CHECK(
      std::filesystem::exists(folders.players.Path() / "replay_remix_2_1.dat"));
}

TEST_CASE("the player's replays can be deleted, and only those") {
  Folders folders;
  constexpr CourseNumber REMIX{.stage = 8, .course = 3};
  WriteFile(folders.shipped.Path() / "replay_1_2.dat", WriteReplay(Made(1)));
  for (const CourseNumber& number : {SECOND, LAST, REMIX}) {
    folders.replays.Store(number, Made(2));
  }
  // What else is there is none of ours.
  for (const char* const name :
       {"savedata.dat", "settings.ini", "replay_7_1.dat", "my replay.dat"}) {
    WriteFile(folders.players.Path() / name, "mine");
  }
  int reports = 0;
  const auto report = [&reports](const DataError&) { ++reports; };
  folders.replays.DeletePlayers(report);
  CHECK(folders.Load(SECOND) == Made(1));
  CHECK(folders.replays.Find() == CourseSet{}.set(1));
  CHECK(
      std::distance(std::filesystem::directory_iterator(folders.players.Path()),
                    std::filesystem::directory_iterator{}) == 4);
  folders.replays.DeletePlayers(report);
  CHECK(reports == 0);

  // One that can't go is reported, and the others go.
  std::filesystem::create_directories(folders.players.Path() /
                                      "replay_1_2.dat" / "in the way");
  folders.replays.Store(LAST, Made(2));
  folders.replays.DeletePlayers(report);
  CHECK(reports == 1);
  CHECK(!folders.replays.Find().test(35));
  ReplayFolders(folders.shipped.Path(), std::nullopt).DeletePlayers(report);
  CHECK(reports == 1);
}
