#pragma once

#include "game/course/Course.hpp"
#include "game/course/Road.hpp"
#include "math/space/Vector3.hpp"
#include "render/gpu/Scene.hpp"

#include <cmath>
#include <cstddef>
#include <vector>

namespace ace::tests {

  // How high the triangles are over the road as the game knows it, at places
  // all over an area of its floor. One without a triangle above or below it
  // counts as FAR_OFF, so that a hole can't go unnoticed.
  constexpr float FAR_OFF = 100.0f;

  inline std::vector<float> HeightsOver(
      const game::Course& course, const game::TrackZone& area,
      const std::vector<render::Vertex>& corners) {
    constexpr int ROWS = 97;
    constexpr int COLUMNS = 7;
    // In the middle of each of so many parts.
    const auto middleOf = [](int part, int parts, float begin, float end) {
      const float in =
          (static_cast<float>(part) + 0.5f) / static_cast<float>(parts);
      return begin + in * (end - begin);
    };
    std::vector<float> heights;
    for (int row = 0; row < ROWS; ++row) {
      for (int column = 0; column < COLUMNS; ++column) {
        const game::RoadPlace place = game::PlaceOnRoad(
            static_cast<float>(area.segment) +
                middleOf(row, ROWS, area.begin, area.end),
            static_cast<float>(game::ROAD_LANE) +
                middleOf(column, COLUMNS, area.left, area.right),
            0.0f);
        const math::Vector3 from = PositionInWorld(course, place);
        const math::Vector3 up = RoadOrientation(course, place).up;
        float nearest = FAR_OFF;
        for (std::size_t first = 0; first + 2 < corners.size(); first += 3) {
          // Where the line up from the place meets the triangle.
          const math::Vector3& a = corners.at(first).position;
          const math::Vector3 b = corners.at(first + 1).position - a;
          const math::Vector3 c = corners.at(first + 2).position - a;
          const math::Vector3 side = Cross(up, c);
          const float scale = Dot(b, side);
          if (scale == 0.0f) {
            continue;
          }
          const math::Vector3 out = from - a;
          const math::Vector3 turned = Cross(out, b);
          const float u = Dot(out, side) / scale;
          const float v = Dot(up, turned) / scale;
          const float height = Dot(c, turned) / scale;
          // A place right on an edge belongs to either side.
          constexpr float EDGE = -1.0e-4f;
          if (u >= EDGE && v >= EDGE && u + v <= 1.0f - EDGE &&
              std::abs(height) < std::abs(nearest)) {
            nearest = height;
          }
        }
        heights.push_back(nearest);
      }
    }
    return heights;
  }

}  // namespace ace::tests
