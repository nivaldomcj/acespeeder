#include "game/RoadRide.hpp"

#include "game/CarLook.hpp"
#include "game/Road.hpp"
#include "game/Walls.hpp"

#include <cmath>

namespace ace::game {

  namespace {

    math::Pose PoseAt(const Course& course, float along, float height) {
      const RoadPlace place = PlaceOnRoad(along, ROAD_MIDDLE, height);
      return {
          .position = PositionInWorld(course, place),
          .orientation = RoadOrientation(course, place),
      };
    }

  }  // namespace

  RoadRide::RoadRide(const Course& course)
      : along(std::fmod(course.playerStart,
                        static_cast<float>(course.segments.size() - 1))),
        machine(PoseAt(course, along, DRIVING_HEIGHT)),
        shadow(PoseAt(course, along, SHADOW_HEIGHT)),
        camera(machine.Now()) {}

  void RoadRide::Advance(const Course& course, const Controls& controls) {
    // World units a tick, what the original's opponents settle at.
    constexpr float SPEED = 45.8f;
    // Where the road changes its shape, its surface can be some 100 units
    // higher or lower from one segment to the next.
    constexpr float LONGEST_STEP = 1.5f * SPEED;
    along = AlongRoad(course, along, SPEED);
    const math::Pose next = PoseAt(course, along, DRIVING_HEIGHT);
    const math::Pose nextShadow = PoseAt(course, along, SHADOW_HEIGHT);
    const bool hasJumped =
        Length(next.position - machine.Now().position) > LONGEST_STEP;
    if (hasJumped) {
      machine.JumpTo(next);
      shadow.JumpTo(nextShadow);
    } else {
      machine.MoveTo(next);
      shadow.MoveTo(nextShadow);
    }
    camera.Advance(next, controls, hasJumped);
  }

  const Motion& RoadRide::Machine() const {
    return machine;
  }

  const Motion& RoadRide::Camera() const {
    return camera.Place();
  }

  CarPicture RoadRide::At(float part) const {
    return {
        .machine = machine.At(part),
        .shadow = shadow.At(part),
        .push = 1.0f,
    };
  }

  void RoadRide::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(along);
    machine.AddTo(fingerprint);
    shadow.AddTo(fingerprint);
    camera.AddTo(fingerprint);
  }

}  // namespace ace::game
