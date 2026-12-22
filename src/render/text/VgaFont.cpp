#include "render/text/VgaFont.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace ace::render {

  namespace {

    // clang-format off
#include "VgaFont.inc"
    // clang-format on

  }  // namespace

  Font LoadVgaFont() {
    return {std::vector<std::uint8_t>(VGA_FONT.begin(), VGA_FONT.end()),
            "Px437_IBM_VGA_8x16.ttf"};
  }

}  // namespace ace::render
