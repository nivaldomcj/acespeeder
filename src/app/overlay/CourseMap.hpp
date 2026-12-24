#pragma once

#include "app/display/Strokes.hpp"
#include "game/course/Course.hpp"
#include "math/space/Vector3.hpp"

#include <vector>

namespace ace::app {

  // A course seen from above, turned to no side and as large as it can be in
  // a square: from 0 to 1 across, and down from its upper edge. It stands in
  // the middle, with room at the edges for what is drawn on the road.
  class CourseMap {
  public:
    static constexpr float EDGE = 0.08f;

    explicit CourseMap(const game::Course& course);

    // Where a place in the world is on the map, however high it is.
    [[nodiscard]] Point At(const math::Vector3& place) const;

    // The middle of the road, once round from the start line.
    [[nodiscard]] const std::vector<Point>& Road() const;

  private:
    // The world's place in the middle of the map, and the map's part that one
    // of its units takes.
    math::Vector3 middle;
    float scale = 0.0f;
    std::vector<Point> road;
  };

}  // namespace ace::app
