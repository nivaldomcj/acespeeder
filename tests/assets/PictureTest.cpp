#include "MadeBytes.hpp"
#include "PlayerFiles.hpp"
#include "assets/DataError.hpp"
#include "assets/Picture.hpp"
#include "assets/extractor/Sha256.hpp"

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
using ace::tests::Add16;
using ace::tests::Add32;
using ace::tests::GameFiles;
using Catch::Matchers::ContainsSubstring;

namespace {

  // A bitmap of our own, 3 pixels wide and 2 high. Its rows take 12 bytes:
  // 9 of pixels and 3 to fill them up.
  std::vector<std::uint8_t> SmallBitmap() {
    std::vector<std::uint8_t> bitmap{'B', 'M'};
    Add32(bitmap, 78);  // the file's size
    Add32(bitmap, 0);
    Add32(bitmap, 54);  // where the pixels start
    Add32(bitmap, 40);  // the length of the header from here on
    Add32(bitmap, 3);   // width
    Add32(bitmap, 2);   // height
    Add16(bitmap, 1);   // planes
    Add16(bitmap, 24);  // bits a pixel
    Add32(bitmap, 0);   // not compressed
    // The size of the pixels, the printing size and the palette: not read.
    for (int i = 0; i < 5; ++i) {
      Add32(bitmap, 0);
    }
    // The bottom row, then the top one: blue, green, red for each pixel.
    const std::string_view rows =
        "\x01\x02\x03\x04\x05\x06\x07\x08\x09\x63\x63\x63"
        "\x0B\x0C\x0D\x0E\x0F\x10\x11\x12\x13\x63\x63\x63";
    bitmap.insert(bitmap.end(), rows.begin(), rows.end());
    return bitmap;
  }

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
