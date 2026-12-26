#include "render/models/SoftShadow.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ace::render {

  namespace {

    constexpr std::size_t SIDE = 128;

    // One number for each pixel, by rows.
    using Field = std::vector<float>;

    std::size_t At(std::size_t x, std::size_t y) {
      return y * SIDE + x;
    }

    // Whether a place is in a triangle, whichever way its corners run.
    bool IsInside(const assets::ModelTriangle& triangle, float x, float z) {
      bool isLeft = false;
      bool isRight = false;
      for (std::size_t i = 0; i < 3; ++i) {
        const math::Vector3& from = triangle.corners.at(i).position;
        const math::Vector3& to = triangle.corners.at((i + 1) % 3).position;
        const float side =
            (to.x - from.x) * (z - from.z) - (to.z - from.z) * (x - from.x);
        isLeft = isLeft || side < 0.0f;
        isRight = isRight || side > 0.0f;
      }
      return !isLeft || !isRight;
    }

    // 1 where the model is, seen from above, and 0 beside it.
    Field OutlineOf(const assets::Model& model) {
      const auto place = [](std::size_t pixel) {
        const float part = (static_cast<float>(pixel) + 0.5f) / SIDE;
        return (2.0f * part - 1.0f) * SOFT_SHADOW_REACH;
      };
      Field outline(SIDE * SIDE);
      for (std::size_t y = 0; y < SIDE; ++y) {
        for (std::size_t x = 0; x < SIDE; ++x) {
          const bool isCovered = std::ranges::any_of(
              model.triangles, [&](const assets::ModelTriangle& triangle) {
                return IsInside(triangle, place(x), place(y));
              });
          outline.at(At(x, y)) = isCovered ? 1.0f : 0.0f;
        }
      }
      return outline;
    }

    // Each row blurred, and the picture turned over its diagonal: done twice,
    // both ways are, and it is as it was.
    Field BlurredRows(const Field& sharp, float width) {
      const int reach = static_cast<int>(3.0f * width);
      std::vector<float> weights;
      float all = 0.0f;
      for (int away = -reach; away <= reach; ++away) {
        const float part = static_cast<float>(away) / width;
        weights.push_back(std::exp(-0.5f * part * part));
        all += weights.back();
      }
      Field soft(sharp.size());
      for (std::size_t y = 0; y < SIDE; ++y) {
        for (std::size_t x = 0; x < SIDE; ++x) {
          float sum = 0.0f;
          for (std::size_t i = 0; i < weights.size(); ++i) {
            // Nothing is beside the picture: such a number is too large.
            const std::size_t from = x + i - static_cast<std::size_t>(reach);
            if (from < SIDE) {
              sum += weights.at(i) * sharp.at(At(from, y));
            }
          }
          soft.at(At(y, x)) = sum / all;
        }
      }
      return soft;
    }

    Field Blurred(const Field& sharp, float width) {
      return BlurredRows(BlurredRows(sharp, width), width);
    }

  }  // namespace

  assets::Picture SoftShadowOf(const assets::Model& shadow) {
    // In pixels: the shape itself, and the dark around it.
    constexpr float CLOSE = 3.0f;
    constexpr float WIDE = 10.0f;
    const Field outline = OutlineOf(shadow);
    const Field close = Blurred(outline, CLOSE);
    const Field wide = Blurred(outline, WIDE);
    assets::Picture picture{.width = SIDE, .height = SIDE};
    picture.pixels.reserve(outline.size() * assets::Picture::BYTES_PER_PIXEL);
    for (std::size_t i = 0; i < outline.size(); ++i) {
      const float dark = 0.6f * close.at(i) + 0.55f * wide.at(i);
      const auto value =
          static_cast<std::uint8_t>(std::lround(255.0f * std::min(dark, 1.0f)));
      picture.pixels.insert(picture.pixels.end(), {value, value, value, 255});
    }
    return picture;
  }

}  // namespace ace::render
