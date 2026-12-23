#include "render/gpu/ScreenCells.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <span>

namespace ace::render {

  ScreenCells::Range ScreenCells::RangeOf(const Rectangle& part) {
    const auto cell = [](float place, std::size_t count) {
      const auto most = static_cast<float>(count);
      return static_cast<std::size_t>(std::clamp(place * most, 0.0f, most));
    };
    const auto after = [](float place, std::size_t count) {
      const auto most = static_cast<float>(count);
      return static_cast<std::size_t>(
          std::clamp(std::ceil(place * most), 0.0f, most));
    };
    return {
        .left = cell(part.left, COLUMNS),
        .top = cell(part.top, ROWS),
        .right = after(part.right, COLUMNS),
        .bottom = after(part.bottom, ROWS),
    };
  }

  void ScreenCells::Mark(const Rectangle& part) {
    const Range range = RangeOf(part);
    for (std::size_t row = range.top; row < range.bottom; ++row) {
      for (std::size_t column = range.left; column < range.right; ++column) {
        cells.at(row).at(column) = true;
      }
    }
  }

  void ScreenCells::Clear() {
    cells = {};
  }

  bool ScreenCells::Meets(const Rectangle& part) const {
    const Range range = RangeOf(part);
    for (std::size_t row = range.top; row < range.bottom; ++row) {
      for (std::size_t column = range.left; column < range.right; ++column) {
        if (cells.at(row).at(column)) {
          return true;
        }
      }
    }
    return false;
  }

  std::vector<Rectangle> ScreenCells::Rectangles() const {
    std::vector<Rectangle> found;
    auto left = cells;
    // One that begins at this cell: as wide as the marked cells go on, and
    // down as far as the rows below are marked all the way. Takes them away.
    const auto take = [&](std::size_t top, std::size_t from) {
      const auto inRow = [&](std::size_t row) {
        return std::span(left.at(row)).subspan(from);
      };
      const auto width = static_cast<std::size_t>(
          std::ranges::find(inRow(top), false) - inRow(top).begin());
      const auto isMarked = [&](std::size_t row) {
        return std::ranges::all_of(inRow(row).first(width), std::identity());
      };
      std::size_t bottom = top;
      while (bottom < ROWS && isMarked(bottom)) {
        std::ranges::fill(inRow(bottom).first(width), false);
        ++bottom;
      }
      const auto part = [](std::size_t cell, std::size_t count) {
        return static_cast<float>(cell) / static_cast<float>(count);
      };
      return Rectangle{
          .left = part(from, COLUMNS),
          .top = part(top, ROWS),
          .right = part(from + width, COLUMNS),
          .bottom = part(bottom, ROWS),
      };
    };
    for (std::size_t row = 0; row < ROWS; ++row) {
      for (std::size_t column = 0; column < COLUMNS; ++column) {
        if (left.at(row).at(column)) {
          found.push_back(take(row, column));
        }
      }
    }
    return found;
  }

}  // namespace ace::render
