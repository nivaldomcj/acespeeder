#include "platform/TouchLayout.hpp"

#include <algorithm>

namespace ace::platform {

  TouchLayout LayOutButtons(const WindowShape& window, float aspect) {
    // In points, as fingers are as large on every screen.
    constexpr float GAP = 8.0f;
    constexpr float EDGE = 20.0f;
    constexpr float SMALLEST_ARROW = 56.0f;
    constexpr float LARGEST_ARROW = 88.0f;
    constexpr float SMALLEST_PUSH = 92.0f;
    constexpr float LARGEST_PUSH = 124.0f;
    constexpr float CORNER = 44.0f;
    // The safe area keeps clear of more than the round corners need.
    constexpr float SPARE = 22.0f;
    const float left = std::max(window.left - SPARE, EDGE);
    const float right = std::max(window.right - SPARE, EDGE);
    const float top = std::max(window.top, EDGE);
    const float bottom = std::max(window.bottom, EDGE);

    // What the picture leaves black on each side, and how much of the
    // window's width there is for each thumb.
    const float beside =
        std::max((window.width - window.height * aspect) / 2.0f, 0.0f);
    const float most = window.width / 2.0f - EDGE;
    const auto fit = [&](float from, float smallest, float largest,
                         float count) {
      const float forBeside = (beside - from - (count - 1.0f) * GAP) / count;
      const float forHalf = (most - from - (count - 1.0f) * GAP) / count;
      // Without room beside the picture there is no reason to be small.
      const float wanted = forBeside >= smallest ? forBeside : largest;
      return std::min(std::clamp(wanted, smallest, largest), forHalf);
    };
    const float arrow = fit(left, SMALLEST_ARROW, LARGEST_ARROW, 2.0f);
    const float push = fit(right, SMALLEST_PUSH, LARGEST_PUSH, 1.0f);

    // Both thumbs' buttons have their middle at the same height: higher on a
    // larger screen, where hands hold it higher, but below the picture where
    // that leaves room for them.
    constexpr float HEIGHT = 0.24f;
    constexpr float HALF = LARGEST_PUSH / 2.0f;
    const float below = (window.height - window.width / aspect) / 2.0f;
    float lift = window.height * HEIGHT;
    if (below > bottom + 2.0f * HALF + GAP) {
      lift = std::min(lift, below - GAP - HALF);
    }
    const float middle = window.height - std::max(lift, bottom + HALF);
    return {
        .steerLeft = {.left = left, .top = middle - arrow / 2, .size = arrow},
        .steerRight =
            {
                .left = left + arrow + GAP,
                .top = middle - arrow / 2,
                .size = arrow,
            },
        .push =
            {
                .left = window.width - right - push,
                .top = middle - push / 2,
                .size = push,
            },
        .cornerLeft = {.left = left, .top = top, .size = CORNER},
        .cornerRight =
            {
                .left = window.width - right - CORNER,
                .top = top,
                .size = CORNER,
            },
    };
  }

}  // namespace ace::platform
