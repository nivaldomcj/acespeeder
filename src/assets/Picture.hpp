#pragma once

#include "assets/ByteReader.hpp"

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
    // Red, green, blue and 255 (opaque) for each pixel, row by row from the
    // top.
    std::vector<std::uint8_t> pixels;

    bool operator==(const Picture&) const = default;
  };

  // Reads a Windows bitmap of the one kind the game has: 24 bits a pixel,
  // not compressed, stored from the bottom row up. Throws DataError with
  // the file's name when it is anything else.
  Picture ReadPicture(Bytes content, std::string_view fileName);

}  // namespace ace::assets
