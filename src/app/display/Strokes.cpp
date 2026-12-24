#include "app/display/Strokes.hpp"

#include <algorithm>
#include <cmath>

namespace ace::app {

  float DistanceTo(const Stroke& stroke, const Point& point) {
    const Point along{
        .x = stroke.to.x - stroke.from.x,
        .y = stroke.to.y - stroke.from.y,
    };
    const Point off{
        .x = point.x - stroke.from.x,
        .y = point.y - stroke.from.y,
    };
    const float length = along.x * along.x + along.y * along.y;
    const float part =
        length == 0.0f
            ? 0.0f
            : std::clamp((off.x * along.x + off.y * along.y) / length, 0.0f,
                         1.0f);
    return std::hypot(off.x - part * along.x, off.y - part * along.y);
  }

  float CoverAt(float outside) {
    return std::clamp(0.5f - outside, 0.0f, 1.0f);
  }

}  // namespace ace::app
