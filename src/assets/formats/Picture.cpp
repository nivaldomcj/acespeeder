#include "assets/formats/Picture.hpp"

#include "assets/files/DataError.hpp"

#include <algorithm>
#include <array>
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

  Picture InGreys(const Picture& picture) {
    // GreyOf's shares, in whole numbers.
    constexpr int RED = 299;
    constexpr int GREEN = 587;
    constexpr int BLUE = 114;
    constexpr int ALL = 1000;
    Picture greys = picture;
    for (std::size_t at = 0; at < greys.pixels.size();
         at += Picture::BYTES_PER_PIXEL) {
      const int light =
          (RED * greys.pixels.at(at) + GREEN * greys.pixels.at(at + 1) +
           BLUE * greys.pixels.at(at + 2) + ALL / 2) /
          ALL;
      for (std::size_t part = 0; part < 3; ++part) {
        greys.pixels.at(at + part) = static_cast<std::uint8_t>(light);
      }
    }
    return greys;
  }

  namespace {

    // A pixel of the larger picture, and how much of it a pixel of the
    // smaller one covers.
    struct Share {
      std::size_t place = 0;
      std::size_t weight = 0;
    };

    // What the pixel at this place covers when a row of so many pixels
    // becomes one of fewer. All its weights together are the larger length.
    std::vector<Share> SharesOf(std::size_t place, std::size_t large,
                                std::size_t small) {
      const std::size_t begin = place * large;
      const std::size_t end = begin + large;
      std::vector<Share> shares;
      for (std::size_t at = begin / small; at * small < end; ++at) {
        shares.push_back({
            .place = at,
            .weight =
                std::min(end, (at + 1) * small) - std::max(begin, at * small),
        });
      }
      return shares;
    }

  }  // namespace

  Picture HalfSize(const Picture& picture) {
    const std::size_t whole = picture.width * picture.height;
    if (whole == 0) {
      return picture;
    }
    Picture half{
        .width = std::max(picture.width / 2, std::size_t{1}),
        .height = std::max(picture.height / 2, std::size_t{1}),
    };
    half.pixels.reserve(half.width * half.height * Picture::BYTES_PER_PIXEL);
    std::vector<std::vector<Share>> columns;
    columns.reserve(half.width);
    for (std::size_t x = 0; x < half.width; ++x) {
      columns.push_back(SharesOf(x, picture.width, half.width));
    }
    for (std::size_t y = 0; y < half.height; ++y) {
      const std::vector<Share> rows = SharesOf(y, picture.height, half.height);
      for (const std::vector<Share>& across : columns) {
        std::array<std::size_t, Picture::BYTES_PER_PIXEL> sums{};
        for (const Share& row : rows) {
          for (const Share& column : across) {
            const std::size_t at =
                (row.place * picture.width + column.place) * sums.size();
            for (std::size_t part = 0; part < sums.size(); ++part) {
              sums.at(part) += row.weight * column.weight *
                               std::size_t{picture.pixels.at(at + part)};
            }
          }
        }
        for (const std::size_t sum : sums) {
          half.pixels.push_back(
              static_cast<std::uint8_t>((sum + whole / 2) / whole));
        }
      }
    }
    return half;
  }

  Picture FittingWithin(Picture picture, std::size_t longest) {
    while (std::max(picture.width, picture.height) > longest) {
      picture = HalfSize(picture);
    }
    return picture;
  }

  bool IsEnlargementOf(const Picture& picture, const Picture& original) {
    if (original.width == 0 || original.height == 0) {
      return false;
    }
    const std::size_t times = picture.width / original.width;
    return times > 0 && picture.width == times * original.width &&
           picture.height == times * original.height;
  }

}  // namespace ace::assets
