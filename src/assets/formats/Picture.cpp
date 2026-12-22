#include "assets/formats/Picture.hpp"

#include "assets/files/DataError.hpp"

#include <format>

namespace ace::assets {

  Picture ReadPicture(Bytes content, std::string_view fileName) {
    constexpr std::uint16_t SIGNATURE = 0x4D42;  // "BM"
    constexpr std::uint32_t INFO_SIZE = 40;
    constexpr std::uint32_t HEADERS_SIZE = 14 + INFO_SIZE;
    constexpr std::size_t STORED_BYTES_PER_PIXEL = 3;
    // Far more than any of the game's, and no size can overflow.
    constexpr std::uint32_t LONGEST_SIDE = 16'384;

    ByteReader file(content, fileName);
    const bool signature = file.ReadU16() == SIGNATURE;
    file.ReadBytes(8);
    const std::uint32_t pixelsAt = file.ReadU32();
    const bool info = file.ReadU32() == INFO_SIZE;
    const std::uint32_t width = file.ReadU32();
    // Below 0 for a picture stored from the top, so too large here.
    const std::uint32_t height = file.ReadU32();
    const bool planes = file.ReadU16() == 1;
    const bool depth = file.ReadU16() == 8 * STORED_BYTES_PER_PIXEL;
    const bool uncompressed = file.ReadU32() == 0;
    if (!signature || !info || !planes || !depth || !uncompressed ||
        pixelsAt < HEADERS_SIZE || width == 0 || width > LONGEST_SIDE ||
        height == 0 || height > LONGEST_SIDE) {
      throw DataError(
          std::format("{} is not a picture of the kind we read", fileName));
    }

    // Each stored row is filled up to a multiple of 4 bytes.
    const std::size_t rowSize =
        (width * STORED_BYTES_PER_PIXEL + 3) / 4 * std::size_t{4};
    file.Seek(pixelsAt);
    const Bytes stored = file.ReadBytes(rowSize * height);

    Picture picture{.width = width, .height = height};
    picture.pixels.reserve(picture.width * picture.height *
                           Picture::BYTES_PER_PIXEL);
    for (std::size_t row = 0; row < height; ++row) {
      ByteReader pixels(stored.subspan((height - 1 - row) * rowSize, rowSize),
                        fileName);
      for (std::size_t column = 0; column < width; ++column) {
        const std::uint8_t blue = pixels.ReadU8();
        const std::uint8_t green = pixels.ReadU8();
        const std::uint8_t red = pixels.ReadU8();
        picture.pixels.insert(picture.pixels.end(), {red, green, blue, 255});
      }
    }
    return picture;
  }

  Picture WithoutBlack(Picture picture) {
    for (std::size_t at = 0; at < picture.pixels.size();
         at += Picture::BYTES_PER_PIXEL) {
      const bool isBlack = picture.pixels.at(at) == 0 &&
                           picture.pixels.at(at + 1) == 0 &&
                           picture.pixels.at(at + 2) == 0;
      if (isBlack) {
        picture.pixels.at(at + 3) = 0;
      }
    }
    return picture;
  }

}  // namespace ace::assets
