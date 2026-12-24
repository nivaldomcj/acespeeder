#include "MadeBitmap.hpp"
#include "PlayerFiles.hpp"
#include "assets/extractor/archive/Sha256.hpp"
#include "assets/files/DataError.hpp"
#include "assets/formats/Picture.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

using ace::assets::Bytes;
using ace::assets::DataError;
using ace::assets::Picture;
using ace::assets::ReadPicture;
using ace::assets::extractor::Sha256;
using ace::tests::GameFiles;
using ace::tests::SmallBitmap;
using Catch::Matchers::ContainsSubstring;

namespace {

  Picture ReadChanged(std::size_t at, std::uint8_t value) {
    std::vector<std::uint8_t> content = SmallBitmap();
    content.at(at) = value;
    return ReadPicture(content, "small.bmp");
  }

}  // namespace

TEST_CASE("a picture is read from the top row down") {
  const Picture picture = ReadPicture(SmallBitmap(), "small.bmp");
  CHECK(picture.width == 3);
  CHECK(picture.height == 2);
  const std::string_view pixels =
      "\x0D\x0C\x0B\xFF\x10\x0F\x0E\xFF\x13\x12\x11\xFF"
      "\x03\x02\x01\xFF\x06\x05\x04\xFF\x09\x08\x07\xFF";
  CHECK(picture.pixels ==
        std::vector<std::uint8_t>(pixels.begin(), pixels.end()));
}

TEST_CASE("a picture's pixels can start further on") {
  std::vector<std::uint8_t> content = SmallBitmap();
  const std::vector<std::uint8_t> unused(8, 77);
  content.insert(content.begin() + 54, unused.begin(), unused.end());
  content.at(10) += 8;
  CHECK(ReadPicture(content, "small.bmp") ==
        ReadPicture(SmallBitmap(), "small.bmp"));
}

TEST_CASE("a damaged picture or one of another kind is refused") {
  const std::vector<std::uint8_t> content = SmallBitmap();
  for (std::size_t size = 0; size < content.size(); ++size) {
    CHECK_THROWS_AS(ReadPicture(Bytes(content).first(size), "cut.bmp"),
                    DataError);
  }
  CHECK_THROWS_WITH(ReadChanged(0, 'P'), ContainsSubstring("small.bmp"));
  // Where the pixels start (past the end, then inside the headers), the
  // header's length, width and height (0, then
  // below 0: stored from the top), planes, bits a pixel, compression.
  CHECK_THROWS_AS(ReadChanged(13, 1), DataError);
  CHECK_THROWS_AS(ReadChanged(10, 53), DataError);
  CHECK_THROWS_AS(ReadChanged(14, 12), DataError);
  CHECK_THROWS_AS(ReadChanged(18, 0), DataError);
  CHECK_THROWS_AS(ReadChanged(21, 1), DataError);
  CHECK_THROWS_AS(ReadChanged(22, 0), DataError);
  CHECK_THROWS_AS(ReadChanged(25, 255), DataError);
  CHECK_THROWS_AS(ReadChanged(26, 2), DataError);
  CHECK_THROWS_AS(ReadChanged(28, 8), DataError);
  CHECK_THROWS_AS(ReadChanged(30, 1), DataError);
}

TEST_CASE("all 84 pictures of the game are read") {
  std::size_t pictures = 0;
  std::vector<std::uint8_t> all;
  for (const auto& [name, content] : GameFiles(".bmp")) {
    const Picture picture = ReadPicture(content, name);
    CHECK(picture.pixels.size() ==
          picture.width * picture.height * Picture::BYTES_PER_PIXEL);
    ++pictures;
    all.insert(all.end(), picture.pixels.begin(), picture.pixels.end());
  }
  CHECK(pictures == 84);
  // The same pixels a separate reader, written in Python, finds.
  CHECK(Sha256(all) ==
        "12deae97480cfda333c11c589f1148f7bdf295efd85e286629b6c891dba49ec8");
}

TEST_CASE("black pixels, and only those, can be left out") {
  Picture picture{
      .width = 2,
      .height = 2,
      .pixels = {0, 0, 0, 255, 0, 1, 0, 255, 9, 9, 9, 255, 0, 0, 0, 255},
  };
  const Picture without = ace::assets::WithoutBlack(picture);
  CHECK(without.pixels == std::vector<std::uint8_t>{0, 0, 0, 0, 0, 1, 0, 255, 9,
                                                    9, 9, 255, 0, 0, 0, 0});
}

TEST_CASE("a picture in greys keeps how light its colors look") {
  // Red, green, a blue that is nearly clear, black and white.
  const Picture picture{
      .width = 5,
      .height = 1,
      .pixels =
          {
              255, 0,   0,   255,  //
              0,   255, 0,   255,  //
              0,   0,   255, 9,    //
              0,   0,   0,   255,  //
              255, 255, 255, 255,  //
          },
  };
  const Picture greys = ace::assets::InGreys(picture);
  CHECK(greys.width == 5);
  CHECK(greys.height == 1);
  const std::vector<std::uint8_t> expected{
      76,  76,  76,  255,  //
      150, 150, 150, 255,  //
      29,  29,  29,  9,    //
      0,   0,   0,   255,  //
      255, 255, 255, 255,  //
  };
  CHECK(greys.pixels == expected);
}

namespace {

  // The red parts of a picture whose pixels have the same in all four.
  Picture GrayPicture(std::size_t width, std::size_t height,
                      const std::vector<std::uint8_t>& values) {
    Picture picture{.width = width, .height = height};
    for (const std::uint8_t value : values) {
      picture.pixels.insert(picture.pixels.end(), 4, value);
    }
    return picture;
  }

}  // namespace

TEST_CASE("a picture half as large holds the averages") {
  using ace::assets::HalfSize;
  CHECK(HalfSize(GrayPicture(4, 2,
                             {
                                 0,
                                 10,
                                 200,
                                 100,  //
                                 20,
                                 30,
                                 0,
                                 100,
                             })) == GrayPicture(2, 1, {15, 100}));
  // Each part of the color by itself, halves rounded up.
  CHECK(HalfSize({.width = 2, .height = 1, .pixels = {0, 1, 2, 3, 4, 2, 2, 0}})
            .pixels == std::vector<std::uint8_t>{2, 2, 2, 2});
}

TEST_CASE("half of a picture of an odd size counts every pixel the same") {
  using ace::assets::HalfSize;
  // Five into two: two and a half each.
  CHECK(HalfSize(GrayPicture(5, 1, {100, 50, 20, 200, 90})) ==
        GrayPicture(2, 1, {64, 120}));
  // One row stays one.
  CHECK(HalfSize(GrayPicture(1, 3, {30, 60, 90})) == GrayPicture(1, 1, {60}));
  CHECK(HalfSize(GrayPicture(1, 1, {77})) == GrayPicture(1, 1, {77}));
  // Nothing has no half.
  CHECK(HalfSize({}) == Picture{});
}

TEST_CASE(
    "a picture too large for a graphics processor is halved until it fits") {
  using ace::assets::FittingWithin;
  const Picture wide = GrayPicture(8, 2, std::vector<std::uint8_t>(16, 60));
  CHECK(FittingWithin(wide, 8) == wide);
  CHECK(FittingWithin(wide, 7) ==
        GrayPicture(4, 1, std::vector<std::uint8_t>(4, 60)));
  CHECK(FittingWithin(wide, 2) == GrayPicture(2, 1, {60, 60}));
  const Picture high = GrayPicture(1, 5, std::vector<std::uint8_t>(5, 60));
  CHECK(FittingWithin(high, 2) == GrayPicture(1, 2, {60, 60}));
}
