#include "render/course/RoadSheet.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace ace::render {

  namespace {

    // The original's sheet has two rows of four small surfaces in its upper
    // half and two large ones, twice as wide and high, in its lower one.
    constexpr std::size_t SMALL_IN_ROW = 4;
    constexpr std::size_t LARGE_IN_ROW = 2;
    constexpr std::size_t SMALL = 8;
    constexpr std::size_t SURFACES = SMALL + LARGE_IN_ROW;
    // On ours each stands in the middle of a room so many small ones wide.
    // Where the sheet's smallest size is one pixel high a room has two, and
    // blends no others into its surface.
    constexpr std::size_t ROOM = 4;

    // How much of a pixel's color is a lamp's: its green over the rest.
    std::uint8_t LampLight(std::uint8_t red, std::uint8_t green,
                           std::uint8_t blue) {
      return static_cast<std::uint8_t>(
          std::max(green - std::max(red, blue), 0));
    }

    // Where a surface is on the original's sheet, in pixels.
    struct Surface {
      std::size_t left = 0;
      std::size_t top = 0;
      std::size_t size = 0;
    };

    Surface SurfaceOf(std::size_t number, std::size_t side) {
      if (number < SMALL) {
        return {
            .left = number % SMALL_IN_ROW * side,
            .top = number / SMALL_IN_ROW * side,
            .size = side,
        };
      }
      return {
          .left = (number - SMALL) * 2 * side,
          .top = 2 * side,
          .size = 2 * side,
      };
    }

  }  // namespace

  assets::Picture RoadSheet(const assets::Picture& original) {
    // Of a small surface.
    const std::size_t side =
        std::max(original.width / SMALL_IN_ROW, std::size_t{1});
    const std::size_t room = ROOM * side;
    assets::Picture sheet{.width = SURFACES * room, .height = 2 * side};
    sheet.pixels.reserve(sheet.width * sheet.height *
                         assets::Picture::BYTES_PER_PIXEL);
    for (std::size_t down = 0; down < sheet.height; ++down) {
      for (std::size_t at = 0; at < sheet.width; ++at) {
        const Surface surface = SurfaceOf(at / room, side);
        const std::size_t margin = (room - surface.size) / 2;
        const std::size_t across =
            std::clamp(at % room, margin, margin + surface.size - 1) - margin;
        const std::size_t x =
            std::min(surface.left + across, original.width - 1);
        const std::size_t y =
            std::min(surface.top + down % surface.size, original.height - 1);
        const std::size_t pixel =
            (y * original.width + x) * assets::Picture::BYTES_PER_PIXEL;
        const std::uint8_t red = original.pixels.at(pixel);
        const std::uint8_t green = original.pixels.at(pixel + 1);
        const std::uint8_t blue = original.pixels.at(pixel + 2);
        const std::uint8_t shine = at / room + 1 == LAMP_SURFACE
                                       ? LampLight(red, green, blue)
                                       : std::uint8_t{0};
        sheet.pixels.insert(sheet.pixels.end(), {red, green, blue, shine});
      }
    }
    return sheet;
  }

  void MoveToRoadSheet(Vertex& corner) {
    const bool isLarge = corner.v >= 0.5f;
    const auto inRow =
        static_cast<float>(isLarge ? LARGE_IN_ROW : SMALL_IN_ROW);
    const float column = std::floor(corner.u * inRow);
    const float row = std::floor(corner.v * inRow);
    // How far across and down the surface, from 0 to 1.
    const float across = corner.u * inRow - column;
    const float down = corner.v * inRow - row;
    const float number =
        column + (isLarge ? static_cast<float>(SMALL) : row * inRow);
    // Of a room's width, and of the sheet's height.
    const float width = isLarge ? 0.5f : 0.25f;
    const float height = isLarge ? 1.0f : 0.5f;
    corner.u = (number + 0.5f + (across - 0.5f) * width) /
               static_cast<float>(SURFACES);
    corner.v = down * height;
  }

}  // namespace ace::render
