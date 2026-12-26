#include "game/camera/PlayersCamera.hpp"

#include "game/base/Ticks.hpp"
#include "math/numbers/Trigonometry.hpp"
#include "math/space/Vector3.hpp"

#include <array>
#include <cstddef>
#include <iterator>

namespace ace::game {

  namespace {

    using math::Orientation;
    using math::Vector3;

    struct View {
      Control control = Control::VIEW_1;
      float distance = 0.0f;
      // How far down it looks, in radians.
      float pitch = 0.0f;
    };
    constexpr std::array VIEWS{
        View{
            .control = Control::VIEW_1,
            .distance = 75.0f,
            .pitch = 0.41866666f,
        },
        View{
            .control = Control::VIEW_2,
            .distance = 100.0f,
            .pitch = 0.48844445f,
        },
        View{
            .control = Control::VIEW_3,
            .distance = 150.0f,
            .pitch = 0.45355555f,
        },
        View{
            .control = Control::VIEW_4,
            .distance = 300.0f,
            .pitch = 0.5233333f,
        },
    };

    const View& ViewAt(int index) {
      return VIEWS.at(static_cast<std::size_t>(index));
    }

    // How fast the camera pitches after each machine. Original: 0x44d4ec.
    float PitchPace(int machine) {
      constexpr std::array<float, MACHINES> PACES{
          2.0f, 1.8f, 1.9f, 2.1f, 1.8f, 2.0f, 1.9f, 2.1f,
      };
      return PACES.at(static_cast<std::size_t>(machine));
    }

    // How much of the way to another orientation something turns in a tick,
    // about each of its own axes.
    struct Pace {
      double pitch = 0.0;
      double yaw = 0.0;
      double roll = 0.0;
    };

    Orientation TurnedTowards(const Orientation& from, const Orientation& to,
                              const Pace& pace) {
      // The small angles between the two, by their sines.
      const double yaw = ToLocal(to.forward, from).x;
      const double pitch = ToLocal(to.up, from).z;
      const double roll = -ToLocal(to.right, from).y;
      const auto part = [](double angle, double turn) {
        return static_cast<float>(angle * turn * ScreenTimeAt(1));
      };
      return math::AroundZ(part(roll, pace.roll)) *
             (math::AroundX(part(pitch, pace.pitch)) *
              (math::AroundY(part(yaw, pace.yaw)) * from));
    }

    Orientation Wanted(const math::Pose& car, const View& view) {
      return math::AroundX(view.pitch) * car.orientation;
    }

    // How far the camera should be, and how much of the way there it goes
    // in a tick: further back while something throws the car forward.
    struct Spring {
      double distance = 0.0;
      double pace = 0.1;
    };

    Spring SpringFor(const Course& course, const ZoneEffect& zone,
                     double distance) {
      if (!zone.isActive) {
        return {.distance = distance};
      }
      if (zone.kind == ZoneKind::RAMP) {
        const float flight =
            course.zones.at(static_cast<std::size_t>(zone.ramp)).flight.ticks;
        const double left = 1.0 - static_cast<double>(zone.age) / flight;
        const double grown = 1.0 - left * left;
        return {.distance = (2.0 * grown + 1.0) * distance};
      }
      constexpr double LENGTH = 24.0;
      const double left = 1.0 - zone.age / LENGTH;
      return {
          .distance = ((1.0 - left * left) * 0.5 + 1.0) * distance,
          .pace = 0.15,
      };
    }

    // How far up and down it sways, only while the car steers hard.
    double SwayOf(float steering, int ticks) {
      constexpr double LEAST = 0.025;
      constexpr double PACE = 1.81818;
      constexpr double HEIGHT = 60.0;
      if (steering >= -LEAST && steering <= LEAST) {
        return 0.0;
      }
      const double past = steering > 0.0f ? steering - LEAST : steering + LEAST;
      return past * math::Sin(ScreenTimeAt(ticks) * PACE) * HEIGHT;
    }

  }  // namespace

  PlayersCamera::PlayersCamera(const CarState& car, int view)
      : view(view),
        distance(ViewAt(view).distance),
        frame(Wanted(car.pose, ViewAt(view))) {
    place.position = car.pose.position - distance * frame.forward;
    place.orientation = LookAhead(car.pose);
  }

  Orientation PlayersCamera::LookAhead(const math::Pose& car) const {
    constexpr Vector3 AHEAD{.y = 30.0f, .z = 25.0f};
    return math::Facing(place.position,
                        car.position + ToWorld(AHEAD, car.orientation),
                        car.orientation.up);
  }

  void PlayersCamera::Advance(const Course& course, const CarState& car,
                              const Controls& controls, int ticks) {
    const View& now = ViewAt(view);
    PickView(controls);
    frame = TurnedTowards(frame, Wanted(car.pose, now),
                          {
                              .pitch = 0.08 * PitchPace(car.machine),
                              .yaw = 0.08,
                              .roll = 0.15,
                          });
    const Spring spring = SpringFor(course, car.zone, now.distance);
    distance = static_cast<float>(distance -
                                  (distance - spring.distance) * spring.pace);
    const Vector3 behind{
        .y = static_cast<float>(SwayOf(car.steering, ticks)),
        .z = -distance,
    };
    place.position = car.pose.position + ToWorld(behind, frame);
    place.orientation = TurnedTowards(place.orientation, LookAhead(car.pose),
                                      {.pitch = 0.3, .yaw = 0.3, .roll = 0.15});
  }

  void PlayersCamera::PickView(const Controls& controls) {
    for (int i = 0; i < std::ssize(VIEWS); ++i) {
      if (controls.IsPressed(ViewAt(i).control)) {
        view = i;
      }
    }
  }

  void PlayersCamera::GoOnFrom(const math::Pose& camera, const CarState& car) {
    place = camera;
    distance = Length(car.pose.position - camera.position);
    frame = math::Facing(camera.position, car.pose.position,
                         car.pose.orientation.up);
  }

  int PlayersCamera::PickedView() const {
    return view;
  }

  const math::Pose& PlayersCamera::Place() const {
    return place;
  }

  void PlayersCamera::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(view);
    fingerprint.Add(distance);
    fingerprint.Add(frame.right);
    fingerprint.Add(frame.up);
    fingerprint.Add(frame.forward);
    fingerprint.Add(place);
  }

}  // namespace ace::game
