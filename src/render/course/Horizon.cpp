#include "render/course/Horizon.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace ace::render {

  namespace {

    // Parts of the picture's height. A sky's picture is 256 rows high, seven
    // of them to a degree near the horizon.
    constexpr float BLACK_EDGE = 10.0f / 256.0f;
    constexpr float HORIZON_END = 26.0f / 256.0f;
    constexpr float HAZE_END = 40.0f / 256.0f;

  }  // namespace

  Color HorizonOf(const assets::Picture& sky) {
    const auto rowAt = [&](float part) {
      return std::min(static_cast<std::size_t>(
                          std::lround(part * static_cast<float>(sky.height))),
                      sky.height - 1);
    };
    const std::size_t rowSize = sky.width * assets::Picture::BYTES_PER_PIXEL;
    const std::size_t begin = rowAt(BLACK_EDGE) * rowSize;
    const std::size_t end = std::max(rowAt(HORIZON_END), std::size_t{1});
    std::array<float, 3> sums{};
    float pixels = 0.0f;
    for (std::size_t at = begin; at < std::max(end * rowSize, begin + rowSize);
         at += assets::Picture::BYTES_PER_PIXEL) {
      for (std::size_t part = 0; part < sums.size(); ++part) {
        sums.at(part) += static_cast<float>(sky.pixels.at(at + part));
      }
      pixels += 1.0f;
    }
    const float whole = 255.0f * pixels;
    return {
        .red = sums.at(0) / whole,
        .green = sums.at(1) / whole,
        .blue = sums.at(2) / whole,
    };
  }

  assets::Picture HazySky(const assets::Picture& sky) {
    const Color horizon = HorizonOf(sky);
    const std::array<float, 3> haze{
        255.0f * horizon.red,
        255.0f * horizon.green,
        255.0f * horizon.blue,
    };
    assets::Picture hazy = sky;
    const std::size_t rowSize = sky.width * assets::Picture::BYTES_PER_PIXEL;
    for (std::size_t y = 0; y < sky.height; ++y) {
      const float height =
          static_cast<float>(y) / static_cast<float>(sky.height);
      const float left =
          std::clamp((HAZE_END - height) / (HAZE_END - BLACK_EDGE), 0.0f, 1.0f);
      // Begins and ends gently.
      const float hidden = left * left * (3.0f - 2.0f * left);
      for (std::size_t at = y * rowSize; at < (y + 1) * rowSize;
           at += assets::Picture::BYTES_PER_PIXEL) {
        for (std::size_t part = 0; part < haze.size(); ++part) {
          std::uint8_t& value = hazy.pixels.at(at + part);
          const auto own = static_cast<float>(value);
          value = static_cast<std::uint8_t>(
              std::lround(own + hidden * (haze.at(part) - own)));
        }
      }
    }
    return hazy;
  }

}  // namespace ace::render
