#include "render/text/TekturFont.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace ace::render {

  namespace {

    // clang-format off
#include "TekturFont.inc"
    // clang-format on

  }  // namespace

  Font LoadTekturFont() {
    return {std::vector<std::uint8_t>(TEKTUR_FONT.begin(), TEKTUR_FONT.end()),
            "Tektur-SBold.ttf"};
  }

}  // namespace ace::render
