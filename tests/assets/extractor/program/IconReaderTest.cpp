#include "PlayerFiles.hpp"
#include "assets/extractor/Installer.hpp"
#include "assets/extractor/program/IconReader.hpp"
#include "assets/files/ByteReader.hpp"
#include "assets/files/DataError.hpp"
#include "assets/files/Files.hpp"

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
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

TEST_CASE("the app's icon for Windows has every size, on a light plate") {
  const std::vector<std::uint8_t> file =
      ReadIcon(ProgramMemory(Program())).windows;
  ace::assets::ByteReader reader(file, "the icon");
  CHECK(reader.ReadU16() == 0);
  CHECK(reader.ReadU16() == 1);
  const std::size_t count = reader.ReadU16();
  REQUIRE(count == 9);
  std::size_t end = 6 + count * 16;
  for (std::size_t i = 0; i < count; ++i) {
    CAPTURE(i);
    reader.Seek(6 + i * 16);
    const std::size_t size = reader.ReadU8() == 0 ? 256 : file.at(6 + i * 16);
    reader.ReadBytes(7);
    const std::size_t length = reader.ReadU32();
    const std::size_t at = reader.ReadU32();
    // One after the other, without gaps.
    CHECK(at == end);
    end += length;
    // A pixel from its left and top: blue, green, red, how opaque.
    const auto pixel = [&](std::size_t x, std::size_t y) {
      reader.Seek(at + 40 + ((size - 1 - y) * size + x) * 4);
      return reader.ReadU32();
    };
    CHECK(pixel(0, 0) >> 24U < 128);
    CHECK(pixel(size / 2, 1) == 0xFFD9DCE3);
    // The middle mark is the black one, blurred a bit in the smallest.
    CHECK((pixel(size / 2, size * 2 / 5) & 0xFFU) < (size < 24 ? 96 : 5));
  }
  CHECK(end == file.size());
}

TEST_CASE("the app's icon for Linux is the largest one for Windows") {
  const AppIcon icon = ReadIcon(ProgramMemory(Program()));
  const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> picture(
      SDL_LoadPNG_IO(
          SDL_IOFromConstMem(icon.picture.data(), icon.picture.size()), true),
      &SDL_DestroySurface);
  REQUIRE(picture);
  REQUIRE(picture->w == 256);
  REQUIRE(picture->h == 256);

  // The largest is the last bitmap there: from its bottom row up, with one
  // bit a pixel after it.
  constexpr std::size_t PIXELS = std::size_t{256} * 256;
  const std::size_t start = icon.windows.size() - PIXELS / 8 - PIXELS * 4;
  bool isSame = true;
  for (int y = 0; y < 256; ++y) {
    for (int x = 0; x < 256; ++x) {
      std::array<std::uint8_t, 4> seen{};
      REQUIRE(SDL_ReadSurfacePixel(picture.get(), x, y, &seen.at(2),
                                   &seen.at(1), &seen.at(0), &seen.at(3)));
      const std::size_t at =
          start + (std::size_t{255} - static_cast<std::size_t>(y)) * 1024 +
          static_cast<std::size_t>(x) * 4;
      isSame = isSame &&
               std::ranges::equal(seen, std::span(icon.windows).subspan(at, 4));
    }
  }
  CHECK(isSame);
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

TEST_CASE("the installer turns into the layers of an Android icon") {
  const Installer installer(ace::tests::LocalFile(ace::tests::INSTALLER));
  const ace::tests::TemporaryFolder temporary("icon");
  const std::filesystem::path resources = temporary.Path() / "res";
  installer.WriteIcon(resources);

  const std::string marks =
      ReadTextFile(resources / "drawable" / "icon_marks.xml");
  const std::string shape =
      ReadTextFile(resources / "drawable" / "icon_shape.xml");
  for (const std::string_view color : {"#040404", "#808080", "#0000ff"}) {
    CHECK(Count(marks, color) == 1);
    CHECK(Count(shape, color) == 0);
  }
  // All the pixels, of which the gray ones are half there in one color.
  CHECK(AreaIn(marks) == 554L * 16 * 16);
  CHECK(AreaIn(shape) == 554L * 16 * 16);
  CHECK(Count(shape, "fillAlpha=\"1.0\"") == 2);
  CHECK(Count(shape, "fillAlpha=\"0.5\"") == 1);

  const std::string icon = ReadTextFile(resources / "mipmap" / "icon.xml");
  for (const std::string_view layer :
       {"@color/icon_ground", "@drawable/icon_marks", "@drawable/icon_shape"}) {
    CHECK(Count(icon, layer) == 1);
  }
  CHECK(Count(ReadTextFile(resources / "values" / "icon.xml"), "#d9dce3") == 1);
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
