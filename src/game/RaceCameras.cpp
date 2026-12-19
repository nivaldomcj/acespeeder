#include "game/RaceCameras.hpp"

#include "game/Road.hpp"
#include "game/Ticks.hpp"
#include "math/Trigonometry.hpp"

#include <array>
#include <cstddef>

namespace ace::game {

  namespace {

    using math::Cos;
    using math::Pose;
    using math::Sin;
    using math::Vector3;

    // A place and what the camera looks at there, in the car's own
    // directions, at a time on the screen's clock.
    struct Mark {
      double time = 0.0;
      Vector3 place;
      Vector3 target;
    };
    using Way = std::array<Mark, 4>;

    constexpr Mark BESIDE{
        .time = 250.0,
        .place = {.x = -150.0f, .y = 20.0f, .z = 100.0f},
    };
    constexpr Mark CLOSE{
        .time = 350.0,
        .place = {.x = -30.0f, .y = 20.0f},
    };
    constexpr Mark BEHIND{
        .time = 450.0,
        .place = {.y = 50.0f, .z = -85.0f},
        .target = {.y = 30.0f, .z = 25.0f},
    };
    constexpr Way FROM_ABOVE{
        Mark{.place = {.x = -300.0f, .y = 5000.0f, .z = 100.0f}},
        BESIDE,
        CLOSE,
        BEHIND,
    };
    constexpr Way FROM_THE_SIDE{
        Mark{
            .place = {.x = 300.0f, .y = 200.0f, .z = 100.0f},
            .target = {.y = 10.0f},
        },
        Mark{
            .time = BESIDE.time,
            .place = BESIDE.place,
            .target = {.y = 10.0f},
        },
        CLOSE,
        BEHIND,
    };

    // Something that stands at place and looks at target, both in the
    // directions of base and seen from it.
    Pose LookingFrom(const Vector3& place, const Vector3& target,
                     const Pose& base) {
      return {
          .position = base.position + ToWorld(place, base.orientation),
          .orientation = math::Facing(place, target) * base.orientation,
      };
    }

    Vector3 At(double x, double y, double z) {
      return {
          .x = static_cast<float>(x),
          .y = static_cast<float>(y),
          .z = static_cast<float>(z),
      };
    }

  }  // namespace

  math::Orientation Swaying(const math::Orientation& camera, int ticks,
                            const HandHeld& hand) {
    constexpr double PACE = 0.03;
    constexpr double PITCH = 0.2;
    constexpr double YAW = 0.3;
    const double time = (ticks + 1) * PACE;
    const auto angle = [time](double pace, double most) {
      return static_cast<float>(Sin(time * pace) * most);
    };
    return math::AroundY(angle(hand.yawPace, YAW)) *
           (math::AroundZ(angle(hand.rollPace, hand.roll)) *
            (math::AroundX(angle(1.0, PITCH)) * camera));
  }

  Pose FlyByCamera(const Course& course, const Pose& car, int ticks) {
    const Way& way = course.camera == 1 ? FROM_THE_SIDE : FROM_ABOVE;
    const double time = ScreenTimeAt(ticks);
    for (std::size_t next = 1; next < way.size(); ++next) {
      const Mark& from = way.at(next - 1);
      const Mark& to = way.at(next);
      if (time < to.time) {
        const auto part =
            static_cast<float>((time - from.time) / (to.time - from.time));
        return LookingFrom(Mix(from.place, to.place, part),
                           Mix(from.target, to.target, part), car);
      }
    }
    return LookingFrom(BEHIND.place, BEHIND.target, car);
  }

  Pose ResultsCamera(const Pose& car, int ticks) {
    constexpr double PACE = 0.02;
    constexpr double RADIUS = 200.0;
    constexpr double HEIGHT = 100.0;
    const double angle = ScreenTimeAt(ticks) * PACE;
    const Vector3 place = car.position + ToWorld(At(Sin(angle) * RADIUS, HEIGHT,
                                                    Cos(angle) * RADIUS),
                                                 car.orientation);
    // Upright, however the car leans.
    return {
        .position = place,
        .orientation = Swaying(math::Facing(place, car.position), ticks),
    };
  }

  Pose FallCamera(const Pose& car, int ticks) {
    const double time = ScreenTimeAt(ticks);
    const double sine = Sin(time * 0.02);
    const double radius = sine * 300.0 + 400.0;
    const Vector3 place{
        .x = static_cast<float>(radius * sine + car.position.x),
        .y = static_cast<float>(Cos(time * 0.025) * 100.0 + 200.0),
        .z = static_cast<float>(radius * Cos(time * 0.02) + car.position.z),
    };
    return {
        .position = place,
        .orientation =
            Swaying(math::Facing(place, car.position), ticks, {.roll = 0.5}),
    };
  }

  Pose TimeOutCamera(const Pose& car, int ticks) {
    // Half a turn, as the original takes it.
    constexpr double HALF = 3.15;
    const double time = ScreenTimeAt(ticks);
    const double radius = (Cos(time * 0.02 + HALF) + 1.0) * 500.0 + 5.0;
    const double height = (Cos(time * 0.005 + HALF) + 1.0) * 400.0 + 50.0;
    Pose camera = LookingFrom(
        At(radius * Cos(time * 0.01), height, radius * Sin(time * 0.01)), {},
        car);
    camera.orientation = Swaying(camera.orientation, ticks);
    return camera;
  }

  Pose PowerDownCamera(const Pose& car, int ticks) {
    const double time = ScreenTimeAt(ticks);
    const double radius = (Cos(time * 0.02) + 2.0) * 100.0;
    const double wide = Sin(time * 0.012) + 1.2;
    const double height = (Cos(time * 0.012) + 1.2) * 0.7;
    Pose camera =
        LookingFrom(At(radius * Cos(time * 0.01) * wide, radius * height,
                       radius * Sin(time * 0.01) * wide),
                    {}, car);
    camera.orientation = Swaying(camera.orientation, ticks);
    return camera;
  }

  Pose GameOverCamera(const Course& course, const Vector3& camera, int ticks) {
    constexpr float SIGN_HEIGHT = 180.0f;
    constexpr double DISTANCE = 140.0;
    constexpr float LEFT = 0.9f;
    const Pose sign =
        PoseOnRoad(course, PlaceOnRoad(0.0f, ROAD_MIDDLE, SIGN_HEIGHT));
    const double time = ScreenTimeAt(ticks);
    // On the side of the sign it is on already.
    const bool isPast =
        ToLocal(camera - sign.position, sign.orientation).z >= 0.0f;
    const double sideways = Sin(time * 0.02) * 25.0;
    const Vector3 goal =
        sign.position +
        ToWorld(At(sideways, Cos(time * (isPast ? 0.03 : 0.015)) * 10.0,
                   Sin(time * 0.01) * 30.0 + (isPast ? DISTANCE : -DISTANCE)),
                sign.orientation);
    const Vector3 place = goal + LEFT * (camera - goal);
    return {
        .position = place,
        .orientation =
            math::Facing(ToLocal(place - sign.position, sign.orientation),
                         At(sideways, Cos(time * 0.015) * 10.0, 0.0)) *
            sign.orientation,
    };
  }

}  // namespace ace::game
