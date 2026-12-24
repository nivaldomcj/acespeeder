#include "render/text/Rim.hpp"

#include "assets/formats/Picture.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ace::render {

  namespace {

    using assets::Picture;

    // One pixel of the brush that goes round the letter, from its middle.
    struct Bristle {
      std::ptrdiff_t place = 0;
      float covers = 0.0f;
    };

    // Round, with a smooth edge; stride: from one row of the picture to the
    // next.
    std::vector<Bristle> Brush(float width, int reach, std::ptrdiff_t stride) {
      std::vector<Bristle> brush;
      for (int y = -reach; y <= reach; ++y) {
        for (int x = -reach; x <= reach; ++x) {
          const float away =
              std::hypot(static_cast<float>(x), static_cast<float>(y));
          // away is from the middle of a pixel, whose side is the letter's.
          const float covers = std::clamp(width + 1.0f - away, 0.0f, 1.0f);
          if (covers > 0.0f) {
            brush.push_back({.place = y * stride + x, .covers = covers});
          }
        }
      }
      return brush;
    }

  }  // namespace

  Letter RimOf(const Letter& letter, float width) {
    const Picture& inside = letter.picture;
    if (inside.pixels.empty()) {
      return {};
    }
    const int reach = static_cast<int>(std::ceil(width + 1.0f));
    const auto pad = static_cast<std::size_t>(reach);
    Letter rim{
        .picture =
            {
                .width = inside.width + 2 * pad,
                .height = inside.height + 2 * pad,
            },
        .left = letter.left - static_cast<float>(reach),
        .top = letter.top - static_cast<float>(reach),
    };
    const std::size_t stride = rim.picture.width;
    std::vector<float> covered(stride * rim.picture.height);
    const auto brush = Brush(width, reach, static_cast<std::ptrdiff_t>(stride));
    const auto covers = [&](std::size_t x, std::size_t y) {
      constexpr float FULL = 255.0f;
      const std::size_t alpha =
          (y * inside.width + x + 1) * Picture::BYTES_PER_PIXEL - 1;
      return static_cast<float>(inside.pixels.at(alpha)) / FULL;
    };
    // The letter's own outermost pixels are free.
    for (std::size_t y = 1; y + 1 < inside.height; ++y) {
      for (std::size_t x = 1; x + 1 < inside.width; ++x) {
        const float here = covers(x, y);
        if (here <= 0.0f) {
          continue;
        }
        const std::size_t middle = (y + pad) * stride + x + pad;
        // Only a pixel at the letter's side can reach out of it.
        const bool isDeep = here >= 1.0f && covers(x - 1, y) >= 1.0f &&
                            covers(x + 1, y) >= 1.0f &&
                            covers(x, y - 1) >= 1.0f &&
                            covers(x, y + 1) >= 1.0f;
        if (isDeep) {
          covered.at(middle) = 1.0f;
          continue;
        }
        for (const Bristle& bristle : brush) {
          float& there = covered.at(static_cast<std::size_t>(
              static_cast<std::ptrdiff_t>(middle) + bristle.place));
          there = std::max(there, here * bristle.covers);
        }
      }
    }
    rim.picture.pixels.reserve(covered.size() * Picture::BYTES_PER_PIXEL);
    for (const float much : covered) {
      const auto alpha =
          static_cast<std::uint8_t>(std::lround(much * RIM_COVERS * 255.0f));
      rim.picture.pixels.insert(rim.picture.pixels.end(), {0, 0, 0, alpha});
    }
    return rim;
  }

}  // namespace ace::render
