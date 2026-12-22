#include "game/car/Walls.hpp"

#include "game/course/Road.hpp"
#include "math/space/Orientation.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace ace::game {

  namespace {

    const CourseSegment& SegmentAt(const Course& course,
                                   const RoadPlace& place) {
      return course.segments.at(static_cast<std::size_t>(place.segment));
    }

    // Takes the car off a wall it has hit, sideways at this speed.
    void BounceOff(const Course& course, CarState& car, float across,
                   double sideways) {
      constexpr double SPEED_KEPT = 0.9;
      constexpr double THRUST_KEPT = 0.97;
      constexpr double POWER_LOST = 0.6;
      car.place.across = across;
      car.thrust = static_cast<float>(car.thrust * THRUST_KEPT);
      car.power = static_cast<float>(car.power - POWER_LOST);
      car.hitAge = 0;
      const math::Orientation road = RoadOrientation(course, car.place);
      const math::Vector3 before = ToLocal(car.velocity, road);
      math::Vector3 after = SPEED_KEPT * before;
      after.x = static_cast<float>(before.x * SPEED_KEPT + sideways);
      car.velocity = ToWorld(after, road);
    }

    WallHit KeepOffSides(const Course& course, const RoadSides& sides,
                         CarState& car) {
      constexpr double BOUNCE = 2.0;
      WallHit hit = WallHit::NONE;
      if (car.place.across <= sides.clearance) {
        BounceOff(course, car, sides.clearance, BOUNCE);
        hit = WallHit::LEFT;
      }
      const float farthest = 1.0f - sides.clearance;
      if (car.place.across >= farthest) {
        BounceOff(course, car, farthest, -BOUNCE);
        hit = WallHit::RIGHT;
      }
      return hit;
    }

    // A car outside the road, less than this far from it, goes to the
    // other distance.
    WallHit KeepOutside(CarState& car, double nearest, double put) {
      float& across = car.place.across;
      if (across < 0.5f && across > -nearest) {
        across = static_cast<float>(-put);
        return WallHit::OUTSIDE;
      }
      if (across >= 0.5f && across < 1.0 + nearest) {
        across = static_cast<float>(1.0 + put);
        return WallHit::OUTSIDE;
      }
      return WallHit::NONE;
    }

    // The road's walls, or a slab's edge, between two heights.
    struct Wall {
      float bottom = 0.0f;
      float top = 0.0f;

      [[nodiscard]] bool IsAt(float height) const {
        return bottom < height && height < top;
      }
    };

    WallHit KeepOnRails(const Course& course, const RoadSides& sides,
                        const Wall& wall, CarState& car) {
      constexpr float FARTHEST = 100.0f;
      auto& [segment, along, lane, across, height] = car.place;
      if (car.isBetweenWalls) {
        if (!car.hasRoad) {
          return WallHit::NONE;
        }
        height = std::clamp(height, -FARTHEST, FARTHEST);
        if (wall.IsAt(height)) {
          return KeepOffSides(course, sides, car);
        }
        // Above or below the walls it can't leave the road either.
        across = std::clamp(across, sides.clearance, 1.0f - sides.clearance);
        return WallHit::NONE;
      }
      if (!car.hasRoad || !wall.IsAt(height)) {
        return WallHit::NONE;
      }
      const double put = double{sides.wallWidth} + sides.clearance;
      if (across < 0.5f) {
        return KeepOutside(car, sides.wallWidth, put);
      }
      // The original has this comparison the wrong way round: on the right,
      // a car that is clear of the wall is drawn to it.
      if (across > 1.0 + sides.wallWidth) {
        across = static_cast<float>(1.0 + put);
        return WallHit::OUTSIDE;
      }
      return WallHit::NONE;
    }

  }  // namespace

  RoadSides SidesAt(const Course& course, const RoadPlace& place) {
    constexpr double CAR = 25.0;
    constexpr double CAR_ON_RAILS = 18.0;
    const CourseSegment& segment = SegmentAt(course, place);
    const CrossSection& start = segment.startSection;
    const double width = RoadWidth(course, place);
    const double car = segment.kind == RoadKind::RAILS ? CAR_ON_RAILS : CAR;
    return {
        .clearance = static_cast<float>(car / width),
        .wallWidth = static_cast<float>(
            (double{start.x.at(ROAD_LANE)} - start.x.at(ROAD_LANE - 1)) /
            width),
    };
  }

  WallHit KeepOffWalls(const Course& course, const RoadSides& sides,
                       CarState& car) {
    const CourseSegment& segment = SegmentAt(course, car.place);
    const auto& y = segment.startSection.y;
    const Wall wall{
        .bottom = y.at(ROAD_LANE - 2) - y.at(ROAD_LANE),
        .top = y.at(ROAD_LANE - 1) - y.at(ROAD_LANE),
    };
    if (segment.kind == RoadKind::GAP) {
      return WallHit::NONE;
    }
    if (segment.kind == RoadKind::RAILS) {
      return KeepOnRails(course, sides, wall, car);
    }

    float& height = car.place.height;
    if (!car.isBetweenWalls) {
      if (segment.kind == RoadKind::SLAB) {
        // Only the road's own edge, which ends where a wall would start.
        const Wall edge{.bottom = wall.top, .top = 0.0f};
        return edge.IsAt(height)
                   ? KeepOutside(car, sides.clearance, sides.clearance)
                   : WallHit::NONE;
      }
      return wall.IsAt(height)
                 ? KeepOutside(car, sides.wallWidth,
                               double{sides.wallWidth} + sides.clearance)
                 : WallHit::NONE;
    }

    if (!car.hasRoad) {
      return WallHit::NONE;
    }
    height = std::max(height, DRIVING_HEIGHT);
    WallHit hit = WallHit::NONE;
    if (segment.kind != RoadKind::SLAB && height <= wall.top + DRIVING_HEIGHT) {
      hit = KeepOffSides(course, sides, car);
    }
    if (segment.kind == RoadKind::TUNNEL && height >= wall.top) {
      height = wall.top;
      car.hitAge = 0;
      hit = WallHit::CEILING;
    }
    return hit;
  }

  math::Vector3 SparksFrom(const Course& course, const CarState& car,
                           WallHit hit) {
    constexpr math::Vector3 ELSEWHERE{.y = 10.0f, .z = -5.0f};
    if (hit != WallHit::LEFT && hit != WallHit::RIGHT) {
      return ELSEWHERE;
    }
    const auto& [segment, along, lane, across, height] = car.place;
    const auto edge =
        static_cast<float>(hit == WallHit::LEFT ? ROAD_LANE : ROAD_LANE + 1);
    // The car has not gone over into the next segment yet, so it can be past
    // the course's last one or before its first: over the start line, as
    // ChangeSegment will take it. The original reads outside its course
    // there. The last segment only closes the loop.
    const auto segments = static_cast<float>(course.segments.size() - 1);
    auto position = static_cast<float>(double{along} + segment);
    if (position < 0.0f) {
      position += segments;
    }
    if (position >= segments) {
      position -= segments;
    }
    const RoadPlace aim = PlaceOnRoad(position, edge, height);
    const math::Vector3 toEdge =
        PositionInWorld(course, aim) - car.pose.position;
    return WallSparksFrom(ToLocal(toEdge, car.pose.orientation));
  }

  math::Vector3 WallSparksFrom(const math::Vector3& toEdge) {
    constexpr double SIDE = 20.0;
    constexpr double AHEAD = 10.0;
    constexpr double BACK = 15.0;
    constexpr float HEIGHT = 10.0f;
    const double x = toEdge.x;
    const double z = toEdge.z;
    // Straight up or down, which the original divides by nothing.
    if (x == 0.0 && z == 0.0) {
      return {.y = HEIGHT, .z = static_cast<float>(-BACK)};
    }
    const auto side = static_cast<float>(x * SIDE / std::sqrt(x * x + z * z));
    const auto ahead =
        static_cast<float>(z * AHEAD / std::sqrt(double{side} * side + z * z));
    return {
        .x = side,
        .y = HEIGHT,
        .z = static_cast<float>(ahead - BACK),
    };
  }

  void FindRoad(const Course& course, const RoadSides& sides, CarState& car) {
    constexpr float REACH_OF_RAILS = 120.0f;
    constexpr double FALLEN = 150.0;
    const auto& [segment, along, lane, across, height] = car.place;
    const CourseSegment& here = SegmentAt(course, car.place);
    car.isBetweenWalls =
        -sides.wallWidth < across && across < 1.0 + sides.wallWidth;
    car.hasRoad = height >= DRIVING_HEIGHT;
    if (here.kind == RoadKind::SLAB) {
      car.isBetweenWalls = 0.0f < across && across < 1.0f;
    } else if (here.kind == RoadKind::RAILS) {
      car.hasRoad = std::abs(height) < REACH_OF_RAILS;
    } else if (here.kind == RoadKind::GAP) {
      car.isBetweenWalls = false;
      car.hasRoad = false;
    }
    // So it never leaves the road, though it can still go off the course.
    if (car.drivesItself) {
      car.isBetweenWalls = true;
      car.hasRoad = true;
    }

    if (here.kind == RoadKind::RAILS) {
      if (height < -FALLEN && (across < 0.0f || across > 1.0f)) {
        car.isOnCourse = false;
      }
      return;
    }
    // The road can rise by 100 and more within this segment, and step up or
    // down at its end. A step at its start doesn't count, here as in the
    // original, which probably meant it to.
    const auto step = [](const CrossSection& from, const CrossSection& to) {
      return std::abs(
          std::trunc(double{from.y.at(ROAD_LANE)} - to.y.at(ROAD_LANE)));
    };
    const CourseSegment& next =
        course.segments.at(static_cast<std::size_t>(segment) + 1);
    const double largest = std::max(step(here.startSection, here.endSection),
                                    step(here.endSection, next.startSection));
    if (height < -largest - FALLEN) {
      car.isOnCourse = false;
    }
  }

}  // namespace ace::game
