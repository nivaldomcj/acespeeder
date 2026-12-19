#include "PlayerFiles.hpp"
#include "assets/CourseFile.hpp"
#include "assets/DataError.hpp"
#include "assets/DataFolder.hpp"
#include "assets/GameText.hpp"
#include "assets/extractor/FontPackage.hpp"
#include "assets/extractor/Installer.hpp"
#include "assets/extractor/ProgramMemory.hpp"
#include "assets/extractor/Sha256.hpp"
#include "assets/extractor/TextReader.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using ace::assets::DataError;
using ace::assets::DataFolder;
using ace::assets::GameText;
using ace::assets::extractor::Cabinet;
using ace::assets::extractor::FontPackage;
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

TEST_CASE("only the supported installer is accepted") {
  CHECK_THROWS_AS(Installer(std::vector<std::uint8_t>(2'616'058)), DataError);
  CHECK_THROWS_AS(FontPackage(std::vector<std::uint8_t>(10)), DataError);
}

TEST_CASE("the installer's 205 files unpack to the right bytes") {
  const std::vector<std::uint8_t> content =
      ace::tests::LocalFile(ace::tests::INSTALLER);
  CHECK(Installer(content).Files().size() == 205);
  // All files back to back, the same bytes cabextract gives.
  CHECK(Sha256(Cabinet::FindIn(content).Unpack()) ==
        "78a4e40641f99937cd81521608c26f98c7ec4e8dbc80eed739d3ccdc61d59025");
}

TEST_CASE("the installer turns into a data folder the game can read") {
  const Installer installer(ace::tests::LocalFile(ace::tests::INSTALLER));
  const ace::tests::TemporaryFolder temporary("data");
  const std::filesystem::path folder = temporary.Path() / "data";
  installer.WriteData(folder);

  CHECK(DataFolder(folder).Path() == folder);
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

TEST_CASE("the font package holds the font and its license") {
  const FontPackage package(ace::tests::LocalFile("originals/arialb32.exe"));
  CHECK(package.License().starts_with("Microsoft TrueType Fonts"));
  CHECK(package.License().ends_with("98052-6399.\n"));
  const std::vector<std::uint8_t> font = package.ReadFont();
  CHECK(font.size() == 117028);
  // A TrueType file's first four bytes.
  CHECK(std::vector<std::uint8_t>(font.begin(), font.begin() + 4) ==
        std::vector<std::uint8_t>{0, 1, 0, 0});

  const ace::tests::TemporaryFolder temporary("font");
  const std::filesystem::path folder = temporary.Path() / "data";
  CHECK_THROWS_AS(package.WriteFont(folder), DataError);
  DataFolder::Begin(folder);
  DataFolder::Finish(folder);
  package.WriteFont(folder);
  CHECK(ace::assets::ReadFile(folder / "fonts" / "AriBlk.TTF") == font);
}
