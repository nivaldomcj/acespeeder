#pragma once

#include "assets/files/ByteReader.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace ace::assets {

  // A texture or a 2D picture.
  struct Picture {
    static constexpr std::size_t BYTES_PER_PIXEL = 4;

    std::size_t width = 0;
    std::size_t height = 0;
    // Red, green, blue and how opaque it is (255 for wholly) for each pixel,
    // row by row from the top. The colors of a pixel that is less than that
    // are darker by as much.
    std::vector<std::uint8_t> pixels;

    bool operator==(const Picture&) const = default;
  };

  // Reads a Windows bitmap of the one kind the game has: 24 bits a pixel,
  // not compressed, stored from the bottom row up. Throws DataError with
  // the file's name when it is anything else.
  Picture ReadPicture(Bytes content, std::string_view fileName);

  // The same without its black pixels: what is behind them shows there, as
  // with the original's 2D pictures. Original: 0x40be00.
  Picture WithoutBlack(Picture picture);

  // The same in greys, each as light as its color looks.
  Picture InGreys(const Picture& picture);

  // The picture half as wide and high, rounded down but never less than a
  // pixel: each pixel is the average of all it covers.
  Picture HalfSize(const Picture& picture);

  // The same, half as large as often as it takes until no side is longer
  // than so many pixels.
  Picture FittingWithin(Picture picture, std::size_t longest);

  // Whether a picture has the shape of another and is a whole number of times
  // as large, or as large.
  bool IsEnlargementOf(const Picture& picture, const Picture& original);

}  // namespace ace::assets
