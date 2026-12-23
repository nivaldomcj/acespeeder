#pragma once

#include "render/gpu/Scene.hpp"

#include <array>
#include <cstddef>
#include <vector>

namespace ace::render {

  // The parts of a picture in which there is something, by its cells: so many
  // side by side, and so many rows of them. Places are parts of the picture,
  // from 0 at its left or its top to 1.
  class ScreenCells {
  public:
    // Also what is only partly in the picture, or not at all.
    void Mark(const Rectangle& part);
    void Clear();

    // Whether a part of the picture has any of it.
    [[nodiscard]] bool Meets(const Rectangle& part) const;

    // Rectangles that cover every marked cell once and no other, as few as
    // are easy to find.
    [[nodiscard]] std::vector<Rectangle> Rectangles() const;

  private:
    static constexpr std::size_t COLUMNS = 20;
    static constexpr std::size_t ROWS = 12;

    // The cells of a part, from the first to before the last.
    struct Range {
      std::size_t left = 0;
      std::size_t top = 0;
      std::size_t right = 0;
      std::size_t bottom = 0;
    };
    static Range RangeOf(const Rectangle& part);

    std::array<std::array<bool, COLUMNS>, ROWS> cells{};
  };

}  // namespace ace::render
