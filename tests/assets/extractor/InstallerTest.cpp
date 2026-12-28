#include "PlayerFiles.hpp"
#include "assets/extractor/Installer.hpp"
#include "assets/extractor/archive/Sha256.hpp"
#include "assets/extractor/program/Edition.hpp"
#include "assets/extractor/program/ProgramMemory.hpp"
#include "assets/extractor/program/TextReader.hpp"
#include "assets/files/DataError.hpp"
#include "assets/files/DataFolder.hpp"
#include "assets/files/Files.hpp"
#include "assets/formats/CourseFile.hpp"
#include "assets/formats/GameText.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using ace::assets::DataError;
using ace::assets::DataFolder;
using ace::assets::GameText;
using ace::assets::extractor::Cabinet;
using ace::assets::extractor::Edition;
using ace::assets::extractor::Installer;
using ace::assets::extractor::ProgramMemory;
using ace::assets::extractor::ReadTexts;
using ace::assets::extractor::Sha256;

namespace {

  constexpr std::string_view PROGRAM = "AceSpeeder_window.exe";

  std::size_t CountFiles(const std::filesystem::path& folder) {
    const std::filesystem::directory_iterator files(folder);
    return static_cast<std::size_t>(std::distance(begin(files), end(files)));
  }

}  // namespace

TEST_CASE("only the supported installers are accepted") {
  using Catch::Matchers::ContainsSubstring;
  CHECK_THROWS_WITH(Installer(std::vector<std::uint8_t>(2'616'058)),
                    ContainsSubstring("acespeeder.exe"));
  CHECK_THROWS_WITH(
      Installer(std::vector<std::uint8_t>(2'710'580), Edition::REMIX),
      ContainsSubstring("acespeederremix.exe"));
}

TEST_CASE("neither installer is taken for the other") {
  const std::vector<std::uint8_t> first =
      ace::tests::LocalFile(ace::tests::INSTALLER);
  const std::vector<std::uint8_t> remix =
      ace::tests::LocalFile(ace::tests::REMIX_INSTALLER);
  CHECK_THROWS_AS(Installer(remix), DataError);
  CHECK_THROWS_AS(Installer(first, Edition::REMIX), DataError);
}

TEST_CASE("the installer's 205 files unpack to the right bytes") {
  const std::vector<std::uint8_t> content =
      ace::tests::LocalFile(ace::tests::INSTALLER);
  CHECK(Installer(content).Files().size() == 205);
  // All files back to back, the same bytes cabextract gives.
  CHECK(Sha256(Cabinet::FindIn(content).Unpack()) ==
        "78a4e40641f99937cd81521608c26f98c7ec4e8dbc80eed739d3ccdc61d59025");
}

TEST_CASE("the remix's 181 files unpack to the right bytes") {
  const std::vector<std::uint8_t> content =
      ace::tests::LocalFile(ace::tests::REMIX_INSTALLER);
  CHECK(Installer(content, Edition::REMIX).Files().size() == 181);
  CHECK(Sha256(Cabinet::FindIn(content).Unpack()) ==
        "913ec7f4624b1238f54dbf1132c71caf3266215968c314aa5ddde4ac91e59058");
}

TEST_CASE("the installer turns into a data folder the game can read") {
  const Installer installer(ace::tests::LocalFile(ace::tests::INSTALLER));
  const ace::tests::TemporaryFolder temporary("data");
  const std::filesystem::path folder = temporary.Path() / "data";
  installer.WriteData(folder);

  CHECK(DataFolder(folder).Path() == folder);
  CHECK_FALSE(DataFolder(folder).HasRemix());
  CHECK(CountFiles(folder / "models") == 57);
  CHECK(CountFiles(folder / "textures") == 84);
  CHECK(CountFiles(folder / "replays") == 36);
  CHECK(CountFiles(folder / "sounds") == 12);
  CHECK(CountFiles(folder / "music") == 8);
  CHECK(CountFiles(folder / "courses") == 36);
  // The five folders, courses, texts and the manifest: no programs.
  CHECK(CountFiles(folder) == 8);

  const std::string course = ace::assets::CourseFileName(5, 5);
  CHECK(course == "courses/6-6.txt");
  CHECK(ace::assets::ReadCourse(ace::assets::ReadTextFile(folder / course),
                                course)
            .gates.size() == 4);
  const GameText texts = GameText::Read(
      ace::assets::ReadTextFile(folder / "texts.txt"), "texts.txt");
  CHECK(texts.Write() ==
        ReadTexts(ProgramMemory(installer.ReadFile(PROGRAM))).Write());
}

TEST_CASE("with the remix's installer the folder has its courses too") {
  const Installer installer(ace::tests::LocalFile(ace::tests::INSTALLER));
  const std::optional<Installer> remix(
      std::in_place, ace::tests::LocalFile(ace::tests::REMIX_INSTALLER),
      Edition::REMIX);
  const ace::tests::TemporaryFolder temporary("both");
  const std::filesystem::path alone = temporary.Path() / "alone";
  const std::filesystem::path both = temporary.Path() / "both";
  installer.WriteData(alone);
  installer.WriteData(both, remix);

  CHECK(DataFolder(both).HasRemix());
  // Its stages follow on from the original's.
  const std::string last = ace::assets::CourseFileName(8, 3);
  CHECK(last == "courses/9-4.txt");
  CHECK(ace::assets::ReadCourse(ace::assets::ReadTextFile(both / last), last)
            .laps == 4);
  CHECK(std::filesystem::exists(both / "replays" / "replay_1_1.dat"));
  CHECK(std::filesystem::exists(both / "replays" / "replay_remix_3_4.dat"));

  // Twelve courses and their replays more, and nothing else: what both games
  // have stays the original's, the pictures the remix redrew too.
  std::set<std::string> added;
  for (const auto& entry :
       std::filesystem::recursive_directory_iterator(both)) {
    const std::filesystem::path name =
        std::filesystem::relative(entry.path(), both);
    CAPTURE(name.string());
    if (!std::filesystem::exists(alone / name)) {
      added.insert(name.parent_path().string());
    } else if (entry.is_regular_file() && name != "manifest.txt") {
      CHECK(ace::assets::ReadFile(entry.path()) ==
            ace::assets::ReadFile(alone / name));
    }
  }
  CHECK(added == std::set<std::string>{"courses", "replays"});
  CHECK(CountFiles(both / "courses") == 48);
  CHECK(CountFiles(both / "replays") == 48);

  SECTION("made again without it, they are gone") {
    installer.WriteData(both);
    CHECK_FALSE(DataFolder(both).HasRemix());
    CHECK(CountFiles(both / "courses") == 36);
    CHECK(CountFiles(both / "replays") == 36);
  }
}

// The table lists every call that draws English text in the original, with
// the text as @address'text' (local, from the disassembly).
TEST_CASE("the texts are the ones the original draws") {
  std::istringstream table(ace::assets::ReadTextFile(
      ace::tests::LocalPath("analysis/text-calls.tsv")));
  const Installer installer(ace::tests::LocalFile(ace::tests::INSTALLER));
  const std::string ours =
      ReadTexts(ProgramMemory(installer.ReadFile(PROGRAM))).Write();

  std::set<std::string> drawn;
  for (std::string line; std::getline(table, line);) {
    const std::size_t start = line.find("\tEN\t@0x");
    const std::size_t open = line.find('\'', start);
    const std::size_t close = line.find("' | ", start);
    if (start != std::string::npos && close != std::string::npos) {
      drawn.insert(line.substr(open + 1, close - open - 1));
    }
  }
  REQUIRE(drawn.size() == 94);
  for (const std::string& text : drawn) {
    CAPTURE(text);
    CHECK(ours.find("=" + text + "\n") != std::string::npos);
  }
  // And nothing else, but for the 14 formats the game puts numbers into and
  // the two lines at the start, which it draws onto the window itself.
  std::istringstream lines(ours);
  int formats = 0;
  int atStart = 0;
  for (std::string line; std::getline(lines, line);) {
    if (line.starts_with('#')) {
      continue;
    }
    CAPTURE(line);
    if (line.starts_with("START_")) {
      ++atStart;
      continue;
    }
    const std::string text = line.substr(line.find('=') + 1);
    if (text.find('%') != std::string::npos) {
      ++formats;
    } else {
      CHECK(drawn.contains(text));
    }
  }
  CHECK(formats == 14);
  CHECK(atStart == 2);
}
