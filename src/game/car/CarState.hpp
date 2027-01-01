#pragma once

#include "game/base/Fingerprint.hpp"
#include "game/course/Course.hpp"
#include "game/course/RaceSetup.hpp"
#include "game/course/Road.hpp"
#include "math/space/Pose.hpp"

#include <optional>

namespace ace::game {

  // Long ago, for what counts the ticks since something happened.
  constexpr int LONG_AGO = 1000;

  // Every car comes to a race as this machine, and one that drives itself
  // pushes and is pushed as this one does, whatever it shows.
  constexpr int SELF_DRIVING_MACHINE = 7;

  // What a zone of the track does to a car.
  struct ZoneEffect {
    // Whether it still acts on the car.
    bool isActive = false;
    ZoneKind kind = ZoneKind::BOOST;
    // Goes up by one each tick, and by one more in each tick in which a
    // boost pad or a jump pushes the car.
    int age = LONG_AGO;
    // The ramp the car flies off, by its place in the course's zones, and
    // where it took off.
    int ramp = 0;
    RoadPlace takeOff;

    bool operator==(const ZoneEffect&) const = default;
  };

  // All that a car keeps from one tick to the next. Numbers are float, as
  // in the original. Original: the structures from 0x44e950 on.
  struct CarState {
    int machine = 0;
    // The place of its middle, always on the road's own lane.
    RoadPlace place{.lane = ROAD_LANE, .across = 0.5f};
    // The same place in the world, and where its nose points.
    math::Pose pose;
    // Each tick moves the car by 1.65 times this, in world units.
    math::Vector3 velocity;
    float thrust = 0.0f;
    // From full left to full right: -0.03 to 0.03.
    float steering = 0.0f;
    // How sharply that turns it. A car that drives itself has the original's.
    int steeringPercent = ORIGINAL_STEERING;
    // Without it the machine is as strong as the original's, and so is every
    // car that drives itself.
    std::optional<MachineStrength> strength;
    // Not yet fallen off.
    bool isOnCourse = true;
    // Between the road's walls, or over where they would be.
    bool isBetweenWalls = true;
    // There is road to land on below the car, or around it.
    bool hasRoad = true;
    bool isInAir = false;
    // Ticks since it took off or landed, counted like hitAge.
    int airAge = LONG_AGO;
    // 0 until it first passes the start, then from 1.
    int lap = 0;
    float power = FULL_POWER;
    // Ticks since it last hit a wall: 1 at the end of the tick of the hit.
    int hitAge = LONG_AGO;
    ZoneEffect zone;
    // Follows the road by itself: the opponents always, the player's car in
    // the fly-by. Original: +0x174.
    bool drivesItself = false;

    void AddTo(Fingerprint& fingerprint) const;

    bool operator==(const CarState&) const = default;
  };

}  // namespace ace::game
