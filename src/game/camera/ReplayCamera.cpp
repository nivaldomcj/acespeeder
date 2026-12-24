#include "game/camera/ReplayCamera.hpp"

#include "game/camera/RaceCameras.hpp"
#include "game/course/Road.hpp"
#include "math/numbers/Trigonometry.hpp"
#include "math/space/Orientation.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace ace::game {

  namespace {

    using math::Vector3;

    // The last segment only closes the loop.
    float SegmentsOf(const Course& course) {
      return static_cast<float>(course.segments.size() - 1);
    }

    // The segments driven since the race's first start.
    float DrivenBy(const Course& course, const CarState& car) {
      return static_cast<float>(car.lap) * SegmentsOf(course) +
             static_cast<float>(car.place.segment) + car.place.along;
    }

    // The same place on the course, from its start on. The original goes
    // outside the course's points with a few shots across the start line,
    // and shows them from anywhere; we don't.
    float Wrapped(const Course& course, float position) {
      const float segments = SegmentsOf(course);
      const float wrapped =
          position - segments * std::floor(position / segments);
      return wrapped < segments ? wrapped : 0.0f;
    }

    bool IsInTunnel(const Course& course, float position) {
      const auto segment =
          static_cast<std::size_t>(std::floor(Wrapped(course, position)));
      return course.segments.at(segment).kind == RoadKind::TUNNEL;
    }

    // From the first point, pulled towards the second, to the third.
    Vector3 OnCurve(const std::array<Vector3, 3>& points, float part) {
      const auto& [from, control, to] = points;
      const float left = 1.0f - part;
      return left * left * (from - control) + part * part * (to - control) +
             control;
    }

  }  // namespace

  ReplayCamera::ReplayCamera(const Random& random) : random(random) {}

  void ReplayCamera::Start(const Course& course, const CarState& car) {
    Pick(course, car, Piece::AROUND);
  }

  bool ReplayCamera::Advance(const Course& course, const CarState& car) {
    const float now = DrivenBy(course, car);
    const bool isPast = end < now;
    if (isPast) {
      Pick(course, car, Piece::AHEAD);
    }
    const bool isBefore = now < begin;
    if (isBefore) {
      Pick(course, car, Piece::BEHIND);
    }
    // Quick at first, then slower and slower.
    const float left = 1.0f - (now - begin) / (end - begin);
    place.position = PointAt(course, car, 1.0f - left * left);
    // The original goes below the ground where the road leans, and shows
    // nothing where the ground and the sky end; we don't.
    place.position.y = std::max(place.position.y, LOWEST);
    place.orientation = Swaying(math::Facing(place.position, car.pose.position),
                                ticks, {.rollPace = 0.2, .yawPace = 0.3});
    ++ticks;
    return isPast || isBefore;
  }

  void ReplayCamera::Pick(const Course& course, const CarState& car,
                          Piece piece) {
    constexpr double LENGTH = 2500.0;
    constexpr double SPREAD = 0.2;
    constexpr double BEHIND_CAR = 0.25;
    const double length = LENGTH / ReachOf(course, car.place.segment).radius +
                          SPREAD - random.Fraction() * SPREAD;
    const double now = DrivenBy(course, car);
    switch (piece) {
      case Piece::AROUND:
        begin = static_cast<float>(now - length * BEHIND_CAR);
        end = static_cast<float>(now + length * (1.0 - BEHIND_CAR));
        break;
      case Piece::AHEAD:
        begin = end;
        end = static_cast<float>(now + length);
        break;
      case Piece::BEHIND:
        end = begin;
        begin = static_cast<float>(now - length);
        break;
    }
    shot = static_cast<Shot>(random.Below(SHOTS));
    // Only those close to the road see anything in a tunnel.
    if (shot > Shot::BESIDE &&
        (IsInTunnel(course, begin) || IsInTunnel(course, end))) {
      shot = Shot::RUN;
    }
    PickPoints(course);
  }

  void ReplayCamera::PickPoints(const Course& course) {
    const float middle = (begin + end) * 0.5f;
    // How far before and after the middle a camera above the road begins and
    // ends, in segments.
    constexpr float RUN_UP = 0.15f;
    // Beside a place in the middle of the road, by its directions.
    const auto beside = [&course](float position, const Vector3& offset) {
      const math::Pose road = PoseOnRoad(
          course, PlaceOnRoad(Wrapped(course, position), ROAD_MIDDLE, 0.0f));
      return road.position + ToWorld(offset, road.orientation);
    };
    auto& [first, second, third] = points;
    // The order of the random numbers is the original's.
    switch (shot) {
      case Shot::RUN:
        first = AboveRoad(course, middle - RUN_UP, 200.0f);
        third = AboveRoad(course, middle + RUN_UP, 150.0f);
        break;
      case Shot::STAND:
        first = AboveRoad(course, middle, 150.0f);
        break;
      case Shot::BESIDE:
        first.z = Anywhere(-50.0, 50.0);
        first.y = Anywhere(20.0, 70.0);
        first.x = Anywhere(-50.0, 50.0);
        break;
      case Shot::CURVE:
        first = beside((begin + middle) * 0.5f,
                       {.x = Anywhere(-500.0, 500.0), .y = 100.0f});
        second = beside(middle, {.x = Anywhere(-500.0, 500.0), .y = 200.0f});
        // One that the original draws and doesn't use.
        random.Next();
        third.y = Anywhere(200.0, 1000.0);
        third.x = Anywhere(-500.0, 500.0);
        third = beside(middle, {.x = third.x, .y = third.y});
        break;
      case Shot::DIVE:
        first = AboveRoad(course, middle - RUN_UP, 600.0f);
        third = AboveRoad(course, middle + RUN_UP, 100.0f);
        break;
      case Shot::AROUND:
        for (Vector3& point : points) {
          point.z = Anywhere(-200.0, 200.0);
          point.y = Anywhere(50.0, 170.0);
          point.x = Anywhere(-200.0, 200.0);
        }
        break;
      case Shot::SPIRAL:
        startAngle = Anywhere(0.0, 6.28);
        turn = Anywhere(-3.14, 3.14);
        startRadius = Anywhere(20.0, 2020.0);
        endRadius = Anywhere(20.0, 120.0);
        break;
    }
  }

  float ReplayCamera::Anywhere(double lowest, double highest) {
    return static_cast<float>(random.Fraction() * (highest - lowest) + lowest);
  }

  Vector3 ReplayCamera::AboveRoad(const Course& course, float position,
                                  float height) {
    constexpr double LEFTMOST = 3.1;
    constexpr double RIGHTMOST = 3.9;
    const float across = Anywhere(LEFTMOST, RIGHTMOST);
    return PositionInWorld(
        course, PlaceOnRoad(Wrapped(course, position), across, height));
  }

  Vector3 ReplayCamera::PointAt(const Course& course, const CarState& car,
                                float part) const {
    // By the directions of the road where the car is.
    const auto fromCar = [&](const Vector3& offset) {
      return car.pose.position +
             ToWorld(offset, RoadOrientation(course, car.place));
    };
    switch (shot) {
      case Shot::RUN:
      case Shot::DIVE:
        return Mix(points.front(), points.back(), part);
      case Shot::STAND:
        return points.front();
      case Shot::BESIDE:
        return fromCar(points.front());
      case Shot::CURVE:
        return OnCurve(points, part);
      case Shot::AROUND:
        return fromCar(OnCurve(points, part));
      case Shot::SPIRAL: {
        constexpr float HIGH = 300.0f;
        constexpr float LOW = 20.0f;
        const float radius = part * endRadius + (1.0f - part) * startRadius;
        const double angle = double{part} * turn + startAngle;
        return fromCar({
            .x = static_cast<float>(math::Cos(angle) * radius),
            .y = (1.0f - part) * HIGH + part * LOW,
            .z = static_cast<float>(math::Sin(angle) * radius),
        });
      }
    }
  }

  ReplayCamera::Shot ReplayCamera::CurrentShot() const {
    return shot;
  }

  const math::Pose& ReplayCamera::Place() const {
    return place;
  }

  void ReplayCamera::AddTo(Fingerprint& fingerprint) const {
    random.AddTo(fingerprint);
    fingerprint.Add(static_cast<int>(shot));
    fingerprint.Add(begin);
    fingerprint.Add(end);
    for (const Vector3& point : points) {
      fingerprint.Add(point);
    }
    fingerprint.Add(startAngle);
    fingerprint.Add(turn);
    fingerprint.Add(startRadius);
    fingerprint.Add(endRadius);
    fingerprint.Add(ticks);
    fingerprint.Add(place);
  }

}  // namespace ace::game
