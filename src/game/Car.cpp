#include "game/Car.hpp"

#include "game/RaceSetup.hpp"
#include "game/Road.hpp"
#include "game/Zones.hpp"
#include "math/Orientation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace ace::game {

  namespace {

    // Each machine's top thrust. Original: 0x44d4cc.
    constexpr std::array<float, MACHINES> TOP_THRUSTS{
        2.85f, 2.55f, 2.7f, 3.0f, 2.55f, 2.85f, 2.7f, 3.0f,
    };

    float TopThrust(int machine) {
      return TOP_THRUSTS.at(static_cast<std::size_t>(machine));
    }

    // World units a tick for each unit of velocity, and of thrust.
    constexpr double PACE = 1.65;

  }  // namespace

  Car::Car(const Course& course, float position, int machine, float power)
      : state{
            .machine = machine,
            .place = PlaceOnRoad(position, ROAD_MIDDLE, DRIVING_HEIGHT),
            .power = power,
        } {
    state.pose = {
        .position = PositionInWorld(course, state.place),
        .orientation = RoadOrientation(course, state.place),
    };
  }

  void Car::Launch(const Course& course) {
    constexpr float SPEED = 30.0f;
    // Whatever the machine.
    constexpr float THRUST = 3.0f;
    state.lap = 1;
    state.thrust = THRUST;
    state.velocity =
        ToWorld({.z = SPEED}, RoadOrientation(course, {.lane = ROAD_LANE}));
  }

  CarEvents Car::Advance(const Course& course, const CarInput& input) {
    CarEvents events;
    if (!FlyOffRamp(course, state)) {
      PushByZone(state);
      events = Drive(course, input);
    }
    SettleOnRoad(course);
    return events;
  }

  bool Car::Fall() {
    constexpr double SPEED_KEPT = 0.95;
    constexpr double GRAVITY = 1.5;
    auto& [position, nose] = state.pose;
    if (position.y <= 0.0f) {
      position.y = 0.0f;
      return true;
    }
    const math::Vector3 before = state.velocity;
    state.velocity = SPEED_KEPT * before;
    state.velocity.y = static_cast<float>(before.y * SPEED_KEPT - GRAVITY);
    const float x = position.x;
    position = position + state.velocity;
    // The original rounds x only once, here and in Drive.
    position.x = static_cast<float>(before.x * SPEED_KEPT + x);
    nose = math::AroundX(0.03f) * (math::AroundZ(0.05f) * nose);
    return false;
  }

  float Car::Push() const {
    return state.thrust / TopThrust(state.machine);
  }

  void Car::ThrustAndSteer(const CarInput& input) {
    constexpr double THRUST_CHANGE = 0.08;
    constexpr double STEERING_CHANGE = 0.004;
    constexpr double STEERING_KEPT = 0.8;
    constexpr float FULL_LOCK = 0.03f;
    constexpr double TURN = 50.0;

    // Letting go doesn't cap it: the flying start's thrust can be higher
    // than the machine's own.
    state.thrust =
        input.button
            ? std::min(static_cast<float>(state.thrust + THRUST_CHANGE),
                       TopThrust(state.machine))
            : std::max(static_cast<float>(state.thrust - THRUST_CHANGE), 0.0f);

    float& steering = state.steering;
    if (input.left) {
      steering = static_cast<float>(steering - STEERING_CHANGE);
    }
    if (input.right) {
      steering = static_cast<float>(steering + STEERING_CHANGE);
    }
    if (!input.left && !input.right) {
      steering = static_cast<float>(steering * STEERING_KEPT);
    }
    steering = std::clamp(steering, -FULL_LOCK, FULL_LOCK);

    const auto angle =
        static_cast<float>(steering * std::abs(double{steering}) * TURN);
    state.pose.orientation = math::AroundY(angle) * state.pose.orientation;
  }

  CarEvents Car::Drive(const Course& course, const CarInput& input) {
    constexpr double SPEED_KEPT = 0.88;
    constexpr double SLIDE = 8.0;
    CarEvents events;
    ThrustAndSteer(input);
    const math::Vector3 pull = Pull(course);
    // Steering also pushes it sideways.
    const math::Vector3 engine{
        .x = static_cast<float>(state.steering * SLIDE),
        .z = static_cast<float>(state.thrust * PACE),
    };
    events.isInZone = EnterZone(course, state);
    ++state.zone.age;

    const math::Orientation& nose = state.pose.orientation;
    const math::Vector3 kept =
        ToWorld(SPEED_KEPT * ToLocal(state.velocity, nose), nose);
    const math::Vector3 gain = ToWorld(engine, nose) + pull;
    state.velocity = kept + gain;
    math::Vector3 move = PACE * state.velocity;
    // Rounded only once, as in the original.
    move.x = static_cast<float>((double{kept.x} + gain.x) * PACE);
    state.place = Moved(course, state.place, move);

    const RoadSides sides = SidesAt(course, state.place);
    events.hit = KeepOffWalls(course, sides, state);
    const int laps = ChangeSegment(course, state.place);
    events.hasFinishedLap = laps > 0 && state.lap > 0;
    state.lap = std::max(state.lap + laps, 0);
    FindRoad(course, sides, state);
    events.hasLanded = LandOrTakeOff(course);
    ++state.airAge;
    ++state.hitAge;
    return events;
  }

  math::Vector3 Car::Pull(const Course& course) const {
    if (!state.isOnCourse) {
      constexpr float GRAVITY = 1.65f;
      return {.y = -GRAVITY};
    }
    // Towards the road, however it leans, also in the air above it.
    float pull = -1.3f;
    const auto& [segment, along, lane, across, height] = state.place;
    if (course.segments.at(static_cast<std::size_t>(segment)).kind ==
            RoadKind::RAILS &&
        state.isBetweenWalls && state.hasRoad) {
      constexpr double FROM_BELOW = -0.02;
      pull = height < DRIVING_HEIGHT
                 ? static_cast<float>((double{height} - DRIVING_HEIGHT) *
                                      FROM_BELOW)
                 : -1.0f;
    }
    return ToWorld({.y = pull}, RoadOrientation(course, state.place));
  }

  bool Car::LandOrTakeOff(const Course& course) {
    const auto segment = static_cast<std::size_t>(state.place.segment);
    if (!state.hasRoad || course.segments.at(segment).kind == RoadKind::RAILS) {
      state.isInAir = true;
      return false;
    }
    const bool isInAir = state.place.height > DRIVING_HEIGHT;
    if (isInAir == state.isInAir) {
      return false;
    }
    state.isInAir = isInAir;
    state.airAge = 0;
    return !isInAir;
  }

  void Car::SettleOnRoad(const Course& course) {
    // It tilts towards the road's slope, a part of the way each tick.
    constexpr double PART = 0.16;
    auto& [position, nose] = state.pose;
    const math::Vector3 up =
        ToLocal(RoadOrientation(course, state.place).up, nose);
    nose = math::AroundX(static_cast<float>(up.z * PART * PACE)) * nose;
    nose = math::AroundZ(
               static_cast<float>(static_cast<float>(up.x * PART) * PACE)) *
           nose;
    position = PositionInWorld(course, state.place);
  }

}  // namespace ace::game
