#include "render/gpu/ScreenCells.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <vector>

using ace::render::Rectangle;
using ace::render::ScreenCells;

namespace {

  // How many of the rectangles a place is in.
  std::ptrdiff_t CountAt(const std::vector<Rectangle>& rectangles, float x,
                         float y) {
    return std::ranges::count_if(rectangles, [&](const Rectangle& part) {
      return part.left <= x && x < part.right && part.top <= y &&
             y < part.bottom;
    });
  }

}  // namespace

TEST_CASE("a picture's marked parts are covered, each once") {
  ScreenCells cells;
  CHECK(cells.Rectangles().empty());
  const std::vector<Rectangle> marked{
      {.left = 0.3f, .top = 0.55f, .right = 0.62f, .bottom = 1.3f},
      // Partly over the first one, small, and at a corner.
      {.left = 0.5f, .top = 0.4f, .right = 0.8f, .bottom = 0.7f},
      {.left = 0.11f, .top = 0.12f, .right = 0.115f, .bottom = 0.125f},
      {.left = 0.95f, .top = -0.5f, .right = 1.5f, .bottom = 0.05f},
  };
  for (const Rectangle& part : marked) {
    cells.Mark(part);
  }
  // Out of the picture on each side.
  cells.Mark({.left = -0.5f, .top = 0.2f, .right = -0.1f, .bottom = 0.3f});
  cells.Mark({.left = 1.1f, .top = 0.2f, .right = 1.3f, .bottom = 0.3f});
  cells.Mark({.left = 0.2f, .top = 1.1f, .right = 0.3f, .bottom = 1.2f});
  cells.Mark({.left = 0.2f, .top = -0.3f, .right = 0.3f, .bottom = -0.1f});

  const std::vector<Rectangle> covering = cells.Rectangles();
  CHECK(covering.size() < 9);
  constexpr int STEPS = 200;
  // No cell is wider or higher than this.
  constexpr float CELL = 0.1f;
  for (int row = 0; row < STEPS; ++row) {
    for (int column = 0; column < STEPS; ++column) {
      const float x = (static_cast<float>(column) + 0.5f) / STEPS;
      const float y = (static_cast<float>(row) + 0.5f) / STEPS;
      const auto isIn = [&](float margin) {
        return std::ranges::any_of(marked, [&](const Rectangle& part) {
          return part.left - margin <= x && x < part.right + margin &&
                 part.top - margin <= y && y < part.bottom + margin;
        });
      };
      const std::ptrdiff_t count = CountAt(covering, x, y);
      const bool isRight = count == 1 ? isIn(CELL) : count == 0 && !isIn(0.0f);
      if (!isRight) {
        FAIL_CHECK("at " << x << ", " << y << ": " << count);
      }
    }
  }

  CHECK(
      cells.Meets({.left = 0.0f, .top = 0.9f, .right = 0.35f, .bottom = 1.0f}));
  CHECK_FALSE(
      cells.Meets({.left = 0.0f, .top = 0.8f, .right = 0.2f, .bottom = 1.0f}));
  CHECK_FALSE(
      cells.Meets({.left = 1.2f, .top = 0.8f, .right = 1.4f, .bottom = 1.0f}));
  cells.Clear();
  CHECK(cells.Rectangles().empty());
}

TEST_CASE("the whole picture is one rectangle") {
  ScreenCells cells;
  cells.Mark({.left = -1.0f, .top = -1.0f, .right = 2.0f, .bottom = 2.0f});
  CHECK(cells.Rectangles() ==
        std::vector{Rectangle{.right = 1.0f, .bottom = 1.0f}});
}
