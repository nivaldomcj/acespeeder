#include "PlayerFiles.hpp"
#include "assets/files/DataError.hpp"
#include "assets/files/DataFolder.hpp"
#include "assets/files/Files.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <filesystem>
#include <format>
#include <string>
#include <string_view>

using ace::assets::DataError;
using ace::assets::DataFolder;
using ace::assets::ReadTextFile;
using ace::assets::WriteFile;
using ace::tests::TemporaryFolder;
using Catch::Matchers::ContainsSubstring;

namespace {

  void Replace(const std::filesystem::path& path, std::string_view from,
               std::string_view to) {
    std::string text = ReadTextFile(path);
    const std::size_t at = text.find(from);
    REQUIRE(at != std::string::npos);
    WriteFile(path, text.replace(at, from.size(), to));
  }

}  // namespace

TEST_CASE("the game opens only a finished data folder of its own version") {
  const TemporaryFolder temporary("manifest");
  const std::filesystem::path folder = temporary.Path() / "data";
  const std::filesystem::path manifest = folder / "manifest.txt";
  CHECK_THROWS_WITH(DataFolder(folder), ContainsSubstring("not in"));

  DataFolder::Begin(folder);
  CHECK_THROWS_WITH(DataFolder(folder), ContainsSubstring("interrupted"));

  DataFolder::Finish(folder);
  CHECK(DataFolder(folder).Path() == folder);

  SECTION("another version") {
    Replace(manifest, std::format("version {}", DataFolder::VERSION),
            "version 999");
    CHECK_THROWS_WITH(DataFolder(folder), ContainsSubstring("version"));
  }
  SECTION("another installer") {
    Replace(manifest, "installer 6", "installer 7");
    CHECK_THROWS_WITH(DataFolder(folder), ContainsSubstring("installer"));
  }
  SECTION("another remix") {
    CHECK_FALSE(DataFolder(folder).HasRemix());
    Replace(manifest, "remix none", "remix 7");
    CHECK_THROWS_WITH(DataFolder(folder), ContainsSubstring("remix"));
  }
  SECTION("with the remix") {
    DataFolder::Finish(folder, true);
    CHECK(DataFolder(folder).HasRemix());
  }
  SECTION("a damaged manifest") {
    WriteFile(manifest, std::string_view("state finished\n"));
    CHECK_THROWS_AS(DataFolder(folder), DataError);
  }
  SECTION("made again in the same place") {
    DataFolder::Begin(folder);
    CHECK_THROWS_AS(DataFolder(folder), DataError);
  }
}

TEST_CASE("a folder with other files in it is left alone") {
  const TemporaryFolder temporary("others");
  const std::filesystem::path other = temporary.Path() / "letter.txt";
  WriteFile(other, std::string_view("dear"));
  // A folder of fonts of the player's own, too.
  const std::filesystem::path font = temporary.Path() / "fonts" / "mine.ttf";
  std::filesystem::create_directory(font.parent_path());
  WriteFile(font, std::string_view("a font"));
  CHECK_THROWS_AS(DataFolder::Begin(temporary.Path()), DataError);
  CHECK(ReadTextFile(other) == "dear");
  CHECK(ReadTextFile(font) == "a font");
  CHECK_FALSE(std::filesystem::exists(temporary.Path() / "manifest.txt"));
}

TEST_CASE("a file that cannot be read is an error, not an empty file") {
  const TemporaryFolder temporary("files");
  const std::filesystem::path empty = temporary.Path() / "empty";
  WriteFile(empty, std::string_view());
  CHECK(ReadTextFile(empty).empty());
  CHECK_THROWS_AS(ReadTextFile(temporary.Path() / "missing"), DataError);
  CHECK_THROWS_AS(ReadTextFile(temporary.Path()), DataError);
}

TEST_CASE("a data folder made again loses what may not be in it any more") {
  const TemporaryFolder temporary("old files");
  const std::filesystem::path folder = temporary.Path() / "data";
  DataFolder::Begin(folder);
  DataFolder::Finish(folder);
  std::filesystem::create_directory(folder / "fonts");
  WriteFile(folder / "fonts" / "old.ttf", std::string_view("a font"));
  std::filesystem::create_directory(folder / "bank");
  WriteFile(folder / "bank" / "bank.dls", std::string_view("a sound bank"));
  // The remix's, which this time may not be there.
  std::filesystem::create_directory(folder / "courses");
  WriteFile(folder / "courses" / "7-1.txt", std::string_view("a course"));
  std::filesystem::create_directory(folder / "replays");
  WriteFile(folder / "replays" / "replay_remix_1_1.dat",
            std::string_view("a replay"));
  WriteFile(folder / "kept.txt", std::string_view("the game's"));
  DataFolder::Begin(folder);
  CHECK_FALSE(std::filesystem::exists(folder / "fonts"));
  CHECK_FALSE(std::filesystem::exists(folder / "bank"));
  CHECK_FALSE(std::filesystem::exists(folder / "courses"));
  CHECK_FALSE(std::filesystem::exists(folder / "replays"));
  CHECK(std::filesystem::exists(folder / "kept.txt"));
}
