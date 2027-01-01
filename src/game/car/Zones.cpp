#include "game/car/Zones.hpp"

#include "game/course/RaceSetup.hpp"
#include "game/course/Road.hpp"
#include "math/space/Orientation.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>

namespace ace::game {

  namespace {

    // How strong a boost pad and a jump are for each machine.
    // Original: 0x44d50c and 0x44d52c.
    constexpr std::array<float, MACHINES> BOOSTS{
        8.0f, 6.0f, 10.0f, 8.0f, 10.0f, 6.0f, 8.0f, 10.0f,
    };
    constexpr std::array<float, MACHINES> JUMPS{
        4.0f, 3.0f, 5.0f, 4.0f, 5.0f, 3.0f, 4.0f, 5.0f,
    };

    bool IsIn(const TrackZone& zone, const RoadPlace& place) {
      constexpr float HIGHEST = 30.0f;
      return place.segment == zone.segment && zone.begin < place.along &&
             place.along < zone.end && zone.left < place.across &&
             place.across < zone.right && place.height < HIGHEST;
    }

    // Where a ramp's flight is after a part of its time. The curve is almost
    // a quadratic Bezier; like the original's, it starts more slowly.
    RoadPlace OnFlight(const RoadPlace& takeOff, const RampFlight& flight,
                       double time) {
      const double end = time * time;
      const double left = 1.0 - end;
      const auto between = [&](double from, double control, double to) {
        return static_cast<float>((to - control) * end +
                                  (from - control) * (left * left) + control);
      };
      const auto along = [](const RoadPlace& place) {
        return double{place.along} + place.segment;
      };
      const auto across = [](const RoadPlace& place) {
        return double{place.across} + place.lane;
      };
      return PlaceOnRoad(
          between(along(takeOff), along(flight.control), along(flight.landing)),
          between(across(takeOff), across(flight.control),
                  across(flight.landing)),
          between(takeOff.height, flight.control.height,
                  flight.landing.height));
    }

  }  // namespace

  bool EnterZone(const Course& course, CarState& car) {
    const auto zone = std::ranges::find_if(
        course.zones,
        [&](const TrackZone& candidate) { return IsIn(candidate, car.place); });
    if (zone == course.zones.end()) {
      return false;
    }
    car.zone.isActive = true;
    car.zone.kind = zone->kind;
    car.zone.age = 0;
    if (zone->kind == ZoneKind::RAMP) {
      car.zone.ramp =
          static_cast<int>(std::distance(course.zones.begin(), zone));
      car.zone.takeOff = car.place;
      car.steering = 0.0f;
    } else {
      // Nothing it did up or down before counts.
      math::Vector3 velocity = ToLocal(car.velocity, car.pose.orientation);
      velocity.y = 0.0f;
      car.velocity = ToWorld(velocity, car.pose.orientation);
    }
    return true;
  }

  void PushByZone(CarState& car) {
    // The age goes up by two a tick here: 8 ticks after the last one inside.
    constexpr int LONGEST = 16;
    if (!car.zone.isActive || car.zone.kind == ZoneKind::RAMP) {
      return;
    }
    if (car.zone.age >= LONGEST) {
      car.zone.isActive = false;
      return;
    }
    ++car.zone.age;
    const auto machine = static_cast<std::size_t>(
        car.drivesItself ? SELF_DRIVING_MACHINE : car.machine);
    math::Vector3 push{
        .z = car.strength ? car.strength->boost : BOOSTS.at(machine),
    };
    if (car.zone.kind == ZoneKind::JUMP) {
      const float jump = car.strength ? car.strength->jump : JUMPS.at(machine);
      push = {.y = jump, .z = jump};
    }
    car.velocity = car.velocity + ToWorld(push, car.pose.orientation);
  }

  bool FlyOffRamp(const Course& course, CarState& car) {
    constexpr float LANDING_SPEED = 50.0f;
    if (!car.zone.isActive || car.zone.kind != ZoneKind::RAMP) {
      return false;
    }
    const RampFlight& flight =
        course.zones.at(static_cast<std::size_t>(car.zone.ramp)).flight;
    if (static_cast<float>(car.zone.age) >= flight.ticks) {
      car.zone.isActive = false;
      car.steering = 0.0f;
      car.velocity = ToWorld({.z = LANDING_SPEED}, car.pose.orientation);
      return false;
    }
    car.place =
        OnFlight(car.zone.takeOff, flight, car.zone.age / double{flight.ticks});
    car.pose.orientation = RoadOrientation(course, car.place);
    ++car.zone.age;
    return true;
  }

}  // namespace ace::game
