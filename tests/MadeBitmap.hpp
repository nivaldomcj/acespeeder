#pragma once

#include "MadeBytes.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace ace::tests {

  // A bitmap of our own, 3 pixels wide and 2 high. Its rows take 12 bytes:
  // 9 of pixels and 3 to fill them up.
  inline std::vector<std::uint8_t> SmallBitmap() {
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

  // One of a single color and any size.
  inline std::vector<std::uint8_t> PlainBitmap(std::uint32_t width,
                                               std::uint32_t height,
                                               std::uint8_t light) {
    const std::uint32_t row = (width * 3 + 3) / 4 * 4;
    std::vector<std::uint8_t> bitmap{'B', 'M'};
    Add32(bitmap, 54 + row * height);
    Add32(bitmap, 0);
    Add32(bitmap, 54);
    Add32(bitmap, 40);
    Add32(bitmap, width);
    Add32(bitmap, height);
    Add16(bitmap, 1);
    Add16(bitmap, 24);
    for (int i = 0; i < 6; ++i) {
      Add32(bitmap, 0);
    }
    bitmap.insert(bitmap.end(), std::size_t{row} * height, light);
    return bitmap;
  }

}  // namespace ace::tests
