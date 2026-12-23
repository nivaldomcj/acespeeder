#include "game/course/Road.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>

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

    // Along one axis, how far the two ends of the stretch are from the
    // curve's control point.
    struct Ends {
      double start = 0.0;
      double end = 0.0;
    };

    Ends EndsFrom(float control, float start, float end) {
      return {.start = double{start} - control, .end = double{end} - control};
    }

    Ends Rounded(const Ends& ends) {
      return {
          .start = static_cast<float>(ends.start),
          .end = static_cast<float>(ends.end),
      };
    }

    // A point of the curve: control, pulled towards both ends.
    float OnCurve(float control, const Ends& ends, float along) {
      const double left = 1.0 - along;
      return static_cast<float>(ends.start * static_cast<float>(left * left) +
                                ends.end * (along * along) + control);
    }

    // The curve's direction, not yet one unit long.
    double SlopeOfCurve(const Ends& ends, float along) {
      const float left = 1.0f - along;
      return 2.0 * (ends.end * along) - 2.0 * (ends.start * left);
    }

    // Looks along a direction of this length, without leaning to a side.
    // Where it has no length the axes stay the world's.
    Orientation Along(const Vector3& direction, double length) {
      if (length == 0.0) {
        return {};
      }
      const Vector3 forward{
          .x = static_cast<float>(direction.x / length),
          .y = static_cast<float>(direction.y / length),
          .z = static_cast<float>(direction.z / length),
      };
      const double flat = std::sqrt(double{forward.z} * forward.z +
                                    double{forward.x} * forward.x);
      const Vector3 right{
          .x = static_cast<float>(forward.z / flat),
          .z = static_cast<float>(-(forward.x / flat)),
      };
      return {
          .right = right,
          .up = Cross(forward, right),
          .forward = forward,
      };
    }

    // Which way the road runs and leans. The bank turns the other way round
    // from AroundZ.
    Orientation OrientationOn(const Stretch& stretch, float along,
                              const Vector3& direction, double length) {
      const float control = stretch.from->controlBank;
      const Ends banks =
          EndsFrom(control, stretch.from->startBank, stretch.to->startBank);
      const float bank = OnCurve(control, banks, along);
      return math::AroundZ(-bank) * Along(direction, length);
    }

    // The three axes of a stretch.
    struct Curve {
      Vector3 control;
      Ends x;
      Ends y;
      Ends z;

      explicit Curve(const Stretch& stretch) : control(stretch.from->control) {
        const Vector3& start = stretch.from->start;
        const Vector3& end = stretch.to->start;
        x = EndsFrom(control.x, start.x, end.x);
        y = EndsFrom(control.y, start.y, end.y);
        z = EndsFrom(control.z, start.z, end.z);
      }

      [[nodiscard]] Vector3 Direction(float along) const {
        return {
            .x = static_cast<float>(SlopeOfCurve(x, along)),
            .y = static_cast<float>(SlopeOfCurve(y, along)),
            .z = static_cast<float>(SlopeOfCurve(z, along)),
        };
      }
    };

    // How far a corner of the road's outline is from the road's middle,
    // in double: between the outlines at the segment's two ends.
    double CornerAt(const std::array<float, CrossSection::CORNERS>& start,
                    const std::array<float, CrossSection::CORNERS>& end,
                    std::size_t corner, float along) {
      const float left = 1.0f - along;
      return double{end.at(corner)} * along + double{start.at(corner)} * left;
    }

    // How wide the road is: along + left = 1, how far it is from the
    // segment's start and to its end.
    double WidthOf(const CourseSegment& segment, float along, float left) {
      const auto width = [](const CrossSection& section) {
        return double{section.x.at(ROAD_LANE + 1)} - section.x.at(ROAD_LANE);
      };
      return width(segment.endSection) * along +
             width(segment.startSection) * left;
    }

    // The place of a point across the road in another segment whose lane is
    // not as wide, or not at the same height, where the two meet.
    void MoveOver(RoadPlace& place, const CrossSection& from,
                  const CrossSection& to) {
      const auto lane = static_cast<std::size_t>(place.lane);
      const auto width = [&](const CrossSection& section) {
        return double{section.x.at(lane + 1)} - section.x.at(lane);
      };
      const auto x =
          static_cast<float>(width(from) * place.across + from.x.at(lane));
      place.across =
          static_cast<float>((double{x} - to.x.at(lane)) / width(to));
      place.height = static_cast<float>(double{place.height} - to.y.at(lane) +
                                        from.y.at(lane));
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

  math::Pose PoseOnRoad(const Course& course, const RoadPlace& place) {
    return {
        .position = PositionInWorld(course, place),
        .orientation = RoadOrientation(course, place),
    };
  }

  math::Pose PlaceOfStartSign(const Course& course) {
    constexpr float HEIGHT = 180.0f;
    return PoseOnRoad(course, PlaceOnRoad(0.0f, ROAD_MIDDLE, HEIGHT));
  }

  Orientation RoadOrientation(const Course& course, const RoadPlace& place) {
    const Stretch stretch = StretchAt(course, place);
    const Curve curve(stretch);
    const Vector3 direction = curve.Direction(place.along);
    // Rounded as in the original: the length, but not all that goes into it.
    const auto length = static_cast<float>(std::sqrt(
        SlopeOfCurve(curve.z, place.along) * direction.z +
        double{direction.y} * direction.y + double{direction.x} * direction.x));
    return OrientationOn(stretch, place.along, direction, length);
  }

  Orientation UprightOrientation(const Course& course, const RoadPlace& place) {
    Vector3 direction = Curve(StretchAt(course, place)).Direction(place.along);
    direction.y = 0.0f;
    Orientation upright = Along(direction, Length(direction));
    upright.up = {.y = 1.0f};
    return upright;
  }

  Vector3 PositionInWorld(const Course& course, const RoadPlace& place) {
    const Stretch stretch = StretchAt(course, place);

    // The same curve and direction as in RoadOrientation, rounded in other
    // places, as in the original: it shows where a course's points are not
    // whole numbers.
    Curve curve(stretch);
    curve.y.end = Rounded(curve.y).end;
    curve.z.end = Rounded(curve.z).end;
    const Vector3 middle{
        .x = OnCurve(curve.control.x, curve.x, place.along),
        .y = OnCurve(curve.control.y, curve.y, place.along),
        .z = OnCurve(curve.control.z, curve.z, place.along),
    };
    curve.y = Rounded(curve.y);
    curve.z = Rounded(curve.z);
    const Vector3 direction = curve.Direction(place.along);
    const auto [right, up, forward] =
        OrientationOn(stretch, place.along, direction,
                      std::sqrt(DoubleDot(direction, direction)));

    // Between two corners of the outline.
    const auto lane = static_cast<std::size_t>(place.lane);
    // The right edge is the last corner itself.
    const std::size_t next = std::min(lane + 1, CrossSection::CORNERS - 1);
    const CrossSection& start = stretch.from->startSection;
    const CrossSection& end = stretch.from->endSection;
    const float left = 1.0f - place.across;
    const double sideways =
        CornerAt(start.x, end.x, next, place.along) * place.across +
        CornerAt(start.x, end.x, lane, place.along) * left;
    const double above =
        CornerAt(start.y, end.y, next, place.along) * place.across +
        CornerAt(start.y, end.y, lane, place.along) * left + place.height;
    return {
        .x = static_cast<float>(above * up.x + sideways * right.x + middle.x),
        .y = static_cast<float>(above * up.y + sideways * right.y + middle.y),
        .z = static_cast<float>(above * up.z + sideways * right.z + middle.z),
    };
  }

  Reach ReachOf(const Course& course, int segment) {
    const auto at = [&](int number, float along) {
      RoadPlace place = PlaceOnRoad(0.0f, ROAD_MIDDLE, 0.0f);
      place.segment = number;
      place.along = along;
      return PositionInWorld(course, place);
    };
    const Vector3 middle = at(segment, 0.5f);
    // It ends where the next one starts, whose outline can differ. After
    // the last there is only the one that closes the loop.
    const bool isLast = segment + 2 == std::ssize(course.segments);
    const Vector3 end = isLast ? at(segment, 1.0f) : at(segment + 1, 0.0f);
    return {
        .middle = middle,
        .radius =
            std::max(Length(at(segment, 0.0f) - middle), Length(end - middle)),
    };
  }

  double RoadWidth(const Course& course, const RoadPlace& place) {
    return WidthOf(*StretchAt(course, place).from, place.along,
                   1.0f - place.along);
  }

  float RoomBeside(const Course& course, const RoadPlace& place) {
    const CourseSegment& segment = *StretchAt(course, place).from;
    std::array<double, CrossSection::CORNERS> corners{};
    for (std::size_t i = 0; i < corners.size(); ++i) {
      corners.at(i) = CornerAt(segment.startSection.x, segment.endSection.x, i,
                               place.along);
    }
    const auto lane = static_cast<std::size_t>(place.lane);
    const double here =
        corners.at(lane) +
        (corners.at(lane + 1) - corners.at(lane)) * place.across;
    const auto [left, right] = std::ranges::minmax(corners);
    return static_cast<float>(std::min(here - left, right - here));
  }

  RoadPlace Moved(const Course& course, const RoadPlace& place,
                  const Vector3& move) {
    // The length of the segment at this place, from a twentieth of it.
    constexpr double PART = 0.05;
    constexpr double PARTS = 20.0;
    RoadPlace ahead = place;
    ahead.along = static_cast<float>(place.along + PART);
    const Vector3 here = PositionInWorld(course, place);
    const Vector3 there = PositionInWorld(course, ahead);
    const auto squared = [](float from, float to) {
      return (double{to} - from) * (double{to} - from);
    };
    const double length =
        std::sqrt(squared(here.z, there.z) + squared(here.y, there.y) +
                  squared(here.x, there.x)) *
        PARTS;
    // Not always the same float as before.
    const auto along = static_cast<float>(ahead.along - PART);
    const auto width = static_cast<float>(
        WidthOf(*StretchAt(course, place).from, along, 1.0f - place.along));

    const Orientation road = RoadOrientation(course, place);
    RoadPlace moved = place;
    moved.height = static_cast<float>(DoubleDot(road.up, move) + place.height);
    moved.along =
        static_cast<float>(DoubleDot(road.forward, move) / length + along);
    moved.across =
        static_cast<float>(DoubleDot(road.right, move) / width + place.across);
    return moved;
  }

  int ChangeSegment(const Course& course, RoadPlace& place) {
    // The last segment only closes the loop.
    const int segments = static_cast<int>(course.segments.size()) - 1;
    const auto segment = [&]() -> const CourseSegment& {
      return course.segments.at(static_cast<std::size_t>(place.segment));
    };
    int laps = 0;
    if (place.along >= 1.0f) {
      const CrossSection& from = segment().endSection;
      place.along -= 1.0f;
      ++place.segment;
      if (place.segment == segments) {
        place.segment = 0;
        ++laps;
      }
      MoveOver(place, from, segment().startSection);
    }
    if (place.along <= 0.0f) {
      const CrossSection& from = segment().startSection;
      place.along += 1.0f;
      --place.segment;
      if (place.segment < 0) {
        place.segment = segments - 1;
        --laps;
      }
      MoveOver(place, from, segment().endSection);
    }
    return laps;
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
