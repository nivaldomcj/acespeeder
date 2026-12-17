#include "game/Road.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace ace::game {

  namespace {

    using math::Orientation;
    using math::Vector3;

    // The two ends of the stretch a place is on. Each stretch ends where
    // the next one starts.
    struct Stretch {
      const CourseSegment* from = nullptr;
      const CourseSegment* to = nullptr;
    };

    Stretch StretchAt(const Course& course, const RoadPlace& place) {
      const auto segment = static_cast<std::size_t>(place.segment);
      return {
          .from = &course.segments.at(segment),
          .to = &course.segments.at(segment + 1),
      };
    }

    // How strongly the curve is pulled from its control point towards the
    // two ends of the stretch.
    struct Weights {
      float start = 0.0f;
      float end = 0.0f;
    };

    // A point of the curve: control, pulled towards both ends.
    Weights CurveWeights(float along) {
      const float left = 1.0f - along;
      return {.start = left * left, .end = along * along};
    }

    // The curve's direction, not yet one unit long.
    Vector3 Direction(const Stretch& stretch, float along) {
      const Vector3& control = stretch.from->control;
      return 2.0f * along * (stretch.to->start - control) -
             2.0f * (1.0f - along) * (stretch.from->start - control);
    }

    // Looks along a direction, without leaning to a side. Where the
    // direction has no length the axes stay the world's.
    Orientation Along(const Vector3& direction) {
      if (Length(direction) == 0.0f) {
        return {};
      }
      return math::Facing({}, direction);
    }

  }  // namespace

  RoadPlace PlaceOnRoad(float position, float across, float height) {
    const float segment = std::floor(position);
    const float lane = std::floor(across);
    return {
        .segment = static_cast<int>(segment),
        .along = position - segment,
        .lane = static_cast<int>(lane),
        .across = across - lane,
        .height = height,
    };
  }

  Orientation RoadOrientation(const Course& course, const RoadPlace& place) {
    const Stretch stretch = StretchAt(course, place);
    const Weights weights = CurveWeights(place.along);
    const float control = stretch.from->controlBank;
    const float bank = control +
                       (stretch.from->startBank - control) * weights.start +
                       (stretch.to->startBank - control) * weights.end;
    // The bank turns the other way round from AroundZ.
    return math::AroundZ(-bank) * Along(Direction(stretch, place.along));
  }

  Orientation UprightOrientation(const Course& course, const RoadPlace& place) {
    Vector3 direction = Direction(StretchAt(course, place), place.along);
    direction.y = 0.0f;
    return Along(direction);
  }

  Vector3 PositionInWorld(const Course& course, const RoadPlace& place) {
    const Stretch stretch = StretchAt(course, place);
    const Weights weights = CurveWeights(place.along);
    const Vector3& control = stretch.from->control;
    const Vector3 middle = control +
                           weights.start * (stretch.from->start - control) +
                           weights.end * (stretch.to->start - control);

    // Between two corners of the outline, and between the outlines at the
    // segment's two ends.
    const auto lane = static_cast<std::size_t>(place.lane);
    // The right edge is the last corner itself.
    const std::size_t next = std::min(lane + 1, CrossSection::CORNERS - 1);
    const auto blend = [&](const auto& start, const auto& end) {
      const auto at = [&](std::size_t corner) {
        return start.at(corner) * (1.0f - place.along) +
               end.at(corner) * place.along;
      };
      return at(lane) * (1.0f - place.across) + at(next) * place.across;
    };
    const CrossSection& start = stretch.from->startSection;
    const CrossSection& end = stretch.from->endSection;
    const float sideways = blend(start.x, end.x);
    const float above = blend(start.y, end.y) + place.height;

    const Orientation road = RoadOrientation(course, place);
    return middle + sideways * road.right + above * road.up;
  }

  float AlongRoad(const Course& course, float position, float distance) {
    // The last segment only closes the loop.
    const auto last = static_cast<float>(course.segments.size() - 1);
    // How long a segment is for the speed here, measured over a hundredth
    // of it that stays inside it: the next one's road can start higher or
    // lower.
    constexpr float PART = 0.01f;
    const float from =
        std::min(position, std::floor(position) + 1.0f - 2.0f * PART);
    const auto at = [&](float place) {
      return PositionInWorld(course, PlaceOnRoad(place, ROAD_MIDDLE, 0.0f));
    };
    const float length = Length(at(from + PART) - at(from)) / PART;
    return std::fmod(position + distance / std::max(length, 100.0f), last);
  }

}  // namespace ace::game
