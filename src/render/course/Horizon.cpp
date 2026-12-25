#include "render/course/Horizon.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace ace::render {

  namespace {

    using assets::Picture;

    // Parts of the picture's height. A sky's picture is 256 rows high, seven
    // of them to a degree near the horizon.
    constexpr float BLACK_EDGE = 10.0f / 256.0f;
    constexpr float HORIZON_END = 26.0f / 256.0f;
    constexpr float HAZE_END = 40.0f / 256.0f;
    // At the other end: where the clouds are still whole, and where they have
    // to be gone, which is before the row that the sky's lid shows, 254.
    constexpr float CLOUDS_BEGIN = 176.0f / 256.0f;
    constexpr float CLOUDS_END = 228.0f / 256.0f;
    constexpr float LID_BEGIN = 214.0f / 256.0f;
    constexpr float LID_END = 246.0f / 256.0f;

    std::size_t RowAt(const Picture& sky, float part) {
      return std::min(static_cast<std::size_t>(
                          std::lround(part * static_cast<float>(sky.height))),
                      sky.height - 1);
    }

    bool IsBlack(const Color& color) {
      constexpr float DARKEST = 8.0f / 255.0f;
      return std::max({color.red, color.green, color.blue}) < DARKEST;
    }

    // Lets the picture go over into a color between two parts of its height,
    // beginning and ending gently: it is all there at the second and beyond.
    void GoOver(Picture& sky, const Color& color, float from, float to) {
      const std::array<float, 3> target{
          255.0f * color.red,
          255.0f * color.green,
          255.0f * color.blue,
      };
      const std::size_t rowSize = sky.width * Picture::BYTES_PER_PIXEL;
      for (std::size_t y = 0; y < sky.height; ++y) {
        const float height =
            static_cast<float>(y) / static_cast<float>(sky.height);
        const float way = std::clamp((height - from) / (to - from), 0.0f, 1.0f);
        const float hidden = way * way * (3.0f - 2.0f * way);
        for (std::size_t at = y * rowSize; at < (y + 1) * rowSize;
             at += Picture::BYTES_PER_PIXEL) {
          for (std::size_t part = 0; part < target.size(); ++part) {
            std::uint8_t& value = sky.pixels.at(at + part);
            const auto own = static_cast<float>(value);
            value = static_cast<std::uint8_t>(
                std::lround(own + hidden * (target.at(part) - own)));
          }
        }
      }
    }

  }  // namespace

  Color ColorOfRows(const Picture& picture, float from, float to) {
    const std::size_t rowSize = picture.width * Picture::BYTES_PER_PIXEL;
    const std::size_t first = RowAt(picture, from);
    const std::size_t end = std::max(RowAt(picture, to), first + 1);
    // Whole numbers: a float stops counting where the sum gets large.
    std::array<std::uint64_t, 3> sums{};
    for (std::size_t at = first * rowSize; at < end * rowSize;
         at += Picture::BYTES_PER_PIXEL) {
      for (std::size_t part = 0; part < sums.size(); ++part) {
        sums.at(part) += picture.pixels.at(at + part);
      }
    }
    const auto whole = static_cast<float>(255 * (end - first) * picture.width);
    return {
        .red = static_cast<float>(sums.at(0)) / whole,
        .green = static_cast<float>(sums.at(1)) / whole,
        .blue = static_cast<float>(sums.at(2)) / whole,
    };
  }

  Color HorizonOf(const Picture& sky) {
    return ColorOfRows(sky, BLACK_EDGE, HORIZON_END);
  }

  Color CloudsOf(const Picture& sky) {
    return ColorOfRows(sky, CLOUDS_BEGIN, CLOUDS_END);
  }

  Picture HazySky(const Picture& sky) {
    Picture hazy = sky;
    GoOver(hazy, HorizonOf(sky), HAZE_END, BLACK_EDGE);
    const Color clouds = CloudsOf(sky);
    if (IsBlack(ColorOfRows(sky, 1.0f, 1.0f)) && !IsBlack(clouds)) {
      GoOver(hazy, clouds, LID_BEGIN, LID_END);
    }
    return hazy;
  }

}  // namespace ace::render
