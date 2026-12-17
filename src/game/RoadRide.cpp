#include "game/RoadRide.hpp"

#include "game/Road.hpp"
#include "math/Orientation.hpp"
#include "math/Trigonometry.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>

namespace ace::game {

  namespace {

    // The race's camera at rest (docs/original.md, Feel): how far it is
    // from the car, and how far down it looks, in radians.
    struct View {
      Control control = Control::VIEW_1;
      float distance = 0.0f;
      float pitch = 0.0f;
    };
    constexpr std::array VIEWS{
        View{.control = Control::VIEW_1, .distance = 75.0f, .pitch = 0.419f},
        View{.control = Control::VIEW_2, .distance = 100.0f, .pitch = 0.488f},
        View{.control = Control::VIEW_3, .distance = 150.0f, .pitch = 0.454f},
        View{.control = Control::VIEW_4, .distance = 300.0f, .pitch = 0.523f},
    };

    math::Pose MachineAt(const Course& course, float along) {
      constexpr float HEIGHT = 5.0f;
      const RoadPlace place = PlaceOnRoad(along, ROAD_MIDDLE, HEIGHT);
      return {
          .position = PositionInWorld(course, place),
          .orientation = RoadOrientation(course, place),
      };
    }

    math::Pose CameraFor(const math::Pose& machine, const View& view) {
      const auto up = static_cast<float>(math::Sin(view.pitch));
      const auto back = static_cast<float>(math::Cos(view.pitch));
      return {
          .position = machine.position +
                      view.distance * (up * machine.orientation.up -
                                       back * machine.orientation.forward),
          .orientation = math::AroundX(view.pitch) * machine.orientation,
      };
    }

    const View& ViewAt(int index) {
      return VIEWS.at(static_cast<std::size_t>(index));
    }

  }  // namespace

  RoadRide::RoadRide(const Course& course)
      : along(std::fmod(course.playerStart,
                        static_cast<float>(course.segments.size() - 1))),
        machine(MachineAt(course, along)),
        camera(CameraFor(machine.Now(), ViewAt(view))) {}

  void RoadRide::Advance(const Course& course, const Controls& controls) {
    // World units a tick, what the original's opponents settle at.
    constexpr float SPEED = 45.8f;
    // Where the road changes its shape, its surface can be some 100 units
    // higher or lower from one segment to the next.
    constexpr float LONGEST_STEP = 1.5f * SPEED;
    along = AlongRoad(course, along, SPEED);
    const math::Pose next = MachineAt(course, along);
    const bool isCut =
        Length(next.position - machine.Now().position) > LONGEST_STEP;
    if (isCut) {
      machine.JumpTo(next);
    } else {
      machine.MoveTo(next);
    }

    int newView = view;
    for (int i = 0; i < std::ssize(VIEWS); ++i) {
      if (controls.IsPressed(ViewAt(i).control)) {
        newView = i;
      }
    }
    const math::Pose pose = CameraFor(machine.Now(), ViewAt(newView));
    if (isCut || newView != view) {
      camera.JumpTo(pose);
    } else {
      camera.MoveTo(pose);
    }
    view = newView;
  }

  const Motion& RoadRide::Machine() const {
    return machine;
  }

  const Motion& RoadRide::Camera() const {
    return camera;
  }

  void RoadRide::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(along);
    fingerprint.Add(view);
    machine.AddTo(fingerprint);
    camera.AddTo(fingerprint);
  }

}  // namespace ace::game
