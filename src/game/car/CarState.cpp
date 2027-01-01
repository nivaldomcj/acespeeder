#include "game/car/CarState.hpp"

namespace ace::game {

  namespace {

    void Add(Fingerprint& fingerprint, const RoadPlace& place) {
      fingerprint.Add(place.segment);
      fingerprint.Add(place.along);
      fingerprint.Add(place.lane);
      fingerprint.Add(place.across);
      fingerprint.Add(place.height);
    }

  }  // namespace

  void CarState::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(machine);
    Add(fingerprint, place);
    fingerprint.Add(pose);
    fingerprint.Add(velocity);
    fingerprint.Add(thrust);
    fingerprint.Add(steering);
    fingerprint.Add(steeringPercent);
    if (strength) {
      strength->AddTo(fingerprint);
    }
    fingerprint.Add(isOnCourse);
    fingerprint.Add(isBetweenWalls);
    fingerprint.Add(hasRoad);
    fingerprint.Add(isInAir);
    fingerprint.Add(airAge);
    fingerprint.Add(lap);
    fingerprint.Add(power);
    fingerprint.Add(hitAge);
    fingerprint.Add(zone.isActive);
    fingerprint.Add(static_cast<int>(zone.kind));
    fingerprint.Add(zone.age);
    fingerprint.Add(zone.ramp);
    Add(fingerprint, zone.takeOff);
    fingerprint.Add(drivesItself);
  }

}  // namespace ace::game
