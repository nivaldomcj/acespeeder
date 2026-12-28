#include "PlayerFiles.hpp"
#include "assets/files/Files.hpp"
#include "render/gpu/Gpu.hpp"
#include "viewer/pictures/PictureFile.hpp"

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using ace::viewer::FreePlace;
using ace::viewer::PathOf;
using ace::viewer::TextOf;
using ace::viewer::WritePicture;

namespace {

  const ace::assets::Picture& TwoPixels() {
    static const ace::assets::Picture PICTURE{
        .width = 2,
        .height = 1,
        .pixels = {10, 20, 30, 255, 40, 50, 60, 255},
    };
    return PICTURE;
  }

}  // namespace

TEST_CASE("a saved picture has every pixel as it was") {
  const ace::tests::TemporaryFolder folder("picture");
  const auto file = folder.Path() / "two.png";
  WritePicture(TwoPixels(), file);
  const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> read(
      SDL_LoadPNG(file.string().c_str()), SDL_DestroySurface);
  REQUIRE(read);
  CHECK(read->w == 2);
  CHECK(read->h == 1);
  std::vector<std::uint8_t> pixel(4);
  REQUIRE(SDL_ReadSurfacePixel(read.get(), 1, 0, pixel.data(), &pixel.at(1),
                               &pixel.at(2), &pixel.at(3)));
  CHECK(pixel == std::vector<std::uint8_t>{40, 50, 60, 255});
}

TEST_CASE("a folder's name can have any letters") {
  // As SDL and the panel have them: UTF-8 on every system.
  const std::string name = "S\xC3\xA3o \xE6\x97\xA5";
  CHECK(TextOf(PathOf(name)) == name);
  const ace::tests::TemporaryFolder folder("picture");
  const auto within = folder.Path() / PathOf(name);
  std::filesystem::create_directories(within);
  const auto file = FreePlace(within, "1-1");
  WritePicture(TwoPixels(), file);
  CHECK(std::filesystem::exists(file));
  CHECK(FreePlace(within, "1-1") == within / "1-1_2.png");
}

TEST_CASE("a picture is never saved over another") {
  const ace::tests::TemporaryFolder folder("picture");
  CHECK(FreePlace(folder.Path(), "1-1") == folder.Path() / "1-1.png");
  ace::assets::WriteFile(folder.Path() / "1-1.png", "taken");
  CHECK(FreePlace(folder.Path(), "1-1") == folder.Path() / "1-1_2.png");
  ace::assets::WriteFile(folder.Path() / "1-1_2.png", "taken");
  CHECK(FreePlace(folder.Path(), "1-1") == folder.Path() / "1-1_3.png");
}

TEST_CASE("a picture that can't be written says so") {
  const ace::tests::TemporaryFolder folder("picture");
  CHECK_THROWS_AS(WritePicture(TwoPixels(), folder.Path() / "none" / "a.png"),
                  ace::render::RenderError);
}
