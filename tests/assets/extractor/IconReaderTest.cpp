#include "PlayerFiles.hpp"
#include "assets/DataError.hpp"
#include "assets/Files.hpp"
#include "assets/extractor/IconReader.hpp"
#include "assets/extractor/Installer.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

using ace::assets::ReadTextFile;
using ace::assets::extractor::AppIcon;
using ace::assets::extractor::Installer;
using ace::assets::extractor::ProgramMemory;
using ace::assets::extractor::ReadIcon;

namespace {

  // The program's bytes, without the player's copy a skip.
  std::vector<std::uint8_t> Program() {
    return Installer(ace::tests::LocalFile(ace::tests::INSTALLER))
        .ReadFile("AceSpeeder_window.exe");
  }

  std::size_t Count(std::string_view text, std::string_view part) {
    std::size_t count = 0;
    for (std::size_t at = text.find(part); at != std::string_view::npos;
         at = text.find(part, at + part.size())) {
      ++count;
    }
    return count;
  }

  // How many square units the shapes cover.
  long AreaIn(const std::string& picture) {
    long area = 0;
    for (std::size_t at = picture.find('h'); at != std::string::npos;
         at = picture.find('h', at + 1)) {
      std::size_t length = 0;
      const std::string rest = picture.substr(at + 1);
      if (rest.empty() || rest.front() < '0' || rest.front() > '9') {
        continue;
      }
      const long width = std::stol(rest, &length);
      area += rest.at(length) == 'v' ? width * 16 : 0;
    }
    return area;
  }

}  // namespace

TEST_CASE("the app's icon is the original's, in a light and a dark look") {
  const AppIcon icon = ReadIcon(ProgramMemory(Program()));

  // Its three colors, each one shape.
  for (const std::string_view color : {"#040404", "#808080", "#0000ff"}) {
    CHECK(Count(icon.light, color) == 1);
    CHECK(Count(icon.dark, color) == 0);
  }
  CHECK(Count(icon.dark, "#ffffff") == 1);
  CHECK(Count(icon.dark, "<path") == 3);
  // 554 of its 48 x 48 pixels can be seen, in both the same ones.
  CHECK(AreaIn(icon.light) == 554L * 16 * 16);
  CHECK(AreaIn(icon.dark) == 554L * 16 * 16);
}

TEST_CASE("the installer turns into an icon document") {
  const Installer installer(ace::tests::LocalFile(ace::tests::INSTALLER));
  const ace::tests::TemporaryFolder temporary("icon");
  const std::filesystem::path document = temporary.Path() / "AppIcon.icon";
  installer.WriteIcon(document);

  const std::string text = ReadTextFile(document / "icon.json");
  for (const std::string_view picture : {"light.svg", "dark.svg"}) {
    CHECK(Count(text, picture) > 0);
    CHECK(ReadTextFile(document / "Assets" / picture).starts_with("<svg"));
  }
}

TEST_CASE("a program with another icon is refused") {
  std::vector<std::uint8_t> program = Program();
  // The header of the largest icon in the file: its size, then its width.
  constexpr std::string_view HEADER{"\x28\0\0\0\x30\0\0\0\x60\0\0\0", 12};
  const std::string_view bytes(
      reinterpret_cast<const char*>(program.data()),  // NOLINT
      program.size());
  const std::size_t at = bytes.find(HEADER);
  REQUIRE(at != std::string_view::npos);
  program.at(at + 4) = 32;
  CHECK_THROWS_AS(ReadIcon(ProgramMemory(program)), ace::assets::DataError);
}
