#include "app/overlay/CourseMap.hpp"

#include "game/course/Road.hpp"

#include <algorithm>
#include <iterator>

namespace ace::app {

  namespace {

    using math::Vector3;

    std::vector<Vector3> MiddleOfRoad(const game::Course& course) {
      // Of each segment, which is one bend at most.
      constexpr int STEPS = 8;
      std::vector<Vector3> places;
      // The last one only closes the loop.
      const auto segments = static_cast<int>(std::ssize(course.segments)) - 1;
      for (int segment = 0; segment < segments; ++segment) {
        // To its own end: where the road's outline changes, the next one's
        // middle starts a little beside it.
        for (int step = 0; step <= STEPS; ++step) {
          game::RoadPlace place =
              game::PlaceOnRoad(0.0f, game::ROAD_MIDDLE, 0.0f);
          place.segment = segment;
          place.along = static_cast<float>(step) / static_cast<float>(STEPS);
          places.push_back(PositionInWorld(course, place));
        }
      }
      return places;
    }

  }  // namespace

  CourseMap::CourseMap(const game::Course& course) {
    const std::vector<Vector3> places = MiddleOfRoad(course);
    if (places.empty()) {
      return;
    }
    const auto [west, east] = std::ranges::minmax(places, {}, &Vector3::x);
    const auto [south, north] = std::ranges::minmax(places, {}, &Vector3::z);
    middle = {
        .x = (west.x + east.x) / 2.0f,
        .z = (south.z + north.z) / 2.0f,
    };
    const float size = std::max(east.x - west.x, north.z - south.z);
    scale = size > 0.0f ? (1.0f - 2.0f * EDGE) / size : 0.0f;
    road.reserve(places.size());
    for (const Vector3& place : places) {
      road.push_back(At(place));
    }
  }

  Point CourseMap::At(const Vector3& place) const {
    constexpr float HALF = 0.5f;
    return {
        .x = HALF + (place.x - middle.x) * scale,
        .y = HALF - (place.z - middle.z) * scale,
    };
  }

  const std::vector<Point>& CourseMap::Road() const {
    return road;
  }

}  // namespace ace::app
