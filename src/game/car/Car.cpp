#include "game/car/Car.hpp"

#include "game/car/Zones.hpp"
#include "game/course/RaceSetup.hpp"
#include "game/course/Road.hpp"
#include "math/space/Orientation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

namespace ace::game {

  namespace {

    // Each machine's top thrust. Original: 0x44d4cc.
    constexpr std::array<float, MACHINES> TOP_THRUSTS{
        2.85f, 2.55f, 2.7f, 3.0f, 2.55f, 2.85f, 2.7f, 3.0f,
    };

    float TopThrust(const CarState& car) {
      return car.strength
                 ? car.strength->topThrust
                 : TOP_THRUSTS.at(static_cast<std::size_t>(car.machine));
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
    state.pose = PoseOnRoad(course, state.place);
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

  std::optional<Bump> Car::PushedBy(const Course& course, const Car& other) {
    constexpr double NEAREST = 40.0;
    constexpr double BOUNCE = 1.9;
    constexpr double POWER_LOST = 0.6;
    const math::Vector3 toOther =
        other.state.pose.position - state.pose.position;
    const double apart = std::sqrt(DoubleDot(toOther, toOther));
    // Right on top of each other there is no way out: the original divides
    // by nothing there. No race brings two cars to the very same point.
    if (!(apart < NEAREST) || apart == 0.0) {
      return std::nullopt;
    }
    // Off with the other one's velocity, nearly twice over, less its own.
    const math::Vector3& theirs = other.state.velocity;
    math::Vector3& velocity = state.velocity;
    velocity = {
        .x = static_cast<float>(theirs.x * BOUNCE - velocity.x),
        .y = static_cast<float>(theirs.y * BOUNCE - velocity.y),
        .z = static_cast<float>(theirs.z * BOUNCE - velocity.z),
    };
    if (!state.drivesItself) {
      state.power = static_cast<float>(state.power - POWER_LOST);
    }
    const auto distance = static_cast<float>(apart);
    const double tooClose = distance - NEAREST;
    const math::Vector3 push{
        .x = static_cast<float>(toOther.x * tooClose / distance),
        .y = static_cast<float>(toOther.y * tooClose / distance),
        .z = static_cast<float>(toOther.z * tooClose / distance),
    };
    // Only moved on the road: it goes over into another segment in its next
    // tick.
    state.place = Moved(course, state.place, push);
    state.pose.position = PositionInWorld(course, state.place);
    return Bump{.toOther = toOther, .distance = distance, .push = push};
  }

  void Car::TakeWheel(int machine, int steeringPercent,
                      const std::optional<MachineStrength>& strength) {
    state.machine = machine;
    state.steeringPercent = steeringPercent;
    state.strength = strength;
    state.drivesItself = false;
  }

  void Car::LetGo() {
    state.machine = 0;
    state.steeringPercent = ORIGINAL_STEERING;
    state.strength.reset();
    state.drivesItself = true;
  }

  float Car::Push() const {
    return state.thrust / TopThrust(state);
  }

  void Car::ThrustAndSteer(const CarInput& input) {
    constexpr double THRUST_CHANGE = 0.08;
    // Not in the original, where a car can only let go.
    constexpr double BRAKE_CHANGE = 0.16;
    constexpr double STEERING_CHANGE = 0.004;
    constexpr double STEERING_KEPT = 0.8;
    constexpr float FULL_LOCK = 0.03f;
    // For the original's steering.
    constexpr double TURN = 50.0;

    // Letting go doesn't cap it: the flying start's thrust can be higher
    // than the machine's own.
    if (state.drivesItself) {
      state.thrust = TOP_THRUSTS.at(SELF_DRIVING_MACHINE);
    } else if (input.brake) {
      state.thrust =
          std::max(static_cast<float>(state.thrust - BRAKE_CHANGE), 0.0f);
    } else if (input.button) {
      state.thrust = std::min(static_cast<float>(state.thrust + THRUST_CHANGE),
                              TopThrust(state));
    } else {
      state.thrust =
          std::max(static_cast<float>(state.thrust - THRUST_CHANGE), 0.0f);
    }

    // The keys steer a car that drives itself too, in the original: they
    // turn its nose before DriveItself does, so that it goes another way by
    // a bit, and they make it lean along with the player's.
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

    const double turn = TURN * state.steeringPercent / ORIGINAL_STEERING;
    const auto angle =
        static_cast<float>(steering * std::abs(double{steering}) * turn);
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
    const math::Vector3 gain = state.drivesItself
                                   ? DriveItself(course, pull)
                                   : ToWorld(engine, nose) + pull;
    state.velocity = kept + gain;
    math::Vector3 move = PACE * state.velocity;
    // Rounded only once, as in the original.
    move.x = static_cast<float>((double{kept.x} + gain.x) * PACE);
    state.place = Moved(course, state.place, move);

    const RoadSides sides = SidesAt(course, state.place);
    events.hit = KeepOffWalls(course, sides, state);
    if (events.hit != WallHit::NONE) {
      events.sparksFrom = SparksFrom(course, state, events.hit);
    }
    const int laps = ChangeSegment(course, state.place);
    events.hasFinishedLap = laps > 0 && state.lap > 0;
    state.lap = std::max(state.lap + laps, 0);
    FindRoad(course, sides, state);
    events.hasLanded = LandOrTakeOff(course);
    ++state.airAge;
    ++state.hitAge;
    return events;
  }

  math::Vector3 Car::DriveItself(const Course& course,
                                 const math::Vector3& pull) {
    constexpr double AHEAD = 0.075;
    constexpr float FAR_TO_THE_SIDE = 100.0f;
    constexpr double TURN = 0.008;
    constexpr double STEERING_KEPT = 0.97;
    constexpr float FULL_LOCK = 0.025f;
    // How many ticks the push would take to get there at full speed.
    constexpr double TICKS_TO_AIM = 0.3;

    RoadPlace aim = state.place;
    aim.along = static_cast<float>(aim.along + AHEAD);
    aim.lane = ROAD_LANE;
    aim.across = ROAD_MIDDLE - ROAD_LANE;
    const math::Vector3 toAim =
        PositionInWorld(course, aim) - state.pose.position;

    float& steering = state.steering;
    const float side = ToLocal(toAim, state.pose.orientation).x;
    if (side > FAR_TO_THE_SIDE) {
      steering = static_cast<float>(steering + TURN);
    } else if (side < -FAR_TO_THE_SIDE) {
      steering = static_cast<float>(steering - TURN);
    } else {
      steering = static_cast<float>(steering * STEERING_KEPT);
    }
    steering = std::clamp(steering, -FULL_LOCK, FULL_LOCK);

    // Where the road runs here, not there.
    state.pose.orientation = RoadOrientation(course, state.place);
    const double scale = std::sqrt(DoubleDot(toAim, toAim)) * TICKS_TO_AIM;
    return {
        .x = static_cast<float>(toAim.x / scale + pull.x),
        .y = static_cast<float>(toAim.y / scale + pull.y),
        .z = static_cast<float>(toAim.z / scale + pull.z),
    };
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
