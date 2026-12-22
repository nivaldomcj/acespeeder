#include "game/camera/RaceCameras.hpp"

#include "game/base/Ticks.hpp"
#include "game/camera/CameraMarks.hpp"
#include "game/course/Road.hpp"
#include "math/numbers/Trigonometry.hpp"

#include <array>

namespace ace::game {

  namespace {

    using math::Cos;
    using math::Pose;
    using math::Sin;
    using math::Vector3;
    using math::VectorOf;

    // In the car's own directions, on the screen's clock.
    using Way = std::array<CameraMark, 4>;

    constexpr CameraMark BESIDE{
        .time = 250.0,
        .place = {.x = -150.0f, .y = 20.0f, .z = 100.0f},
    };
    constexpr CameraMark CLOSE{
        .time = 350.0,
        .place = {.x = -30.0f, .y = 20.0f},
    };
    constexpr CameraMark BEHIND{
        .time = 450.0,
        .place = {.y = 50.0f, .z = -85.0f},
        .target = {.y = 30.0f, .z = 25.0f},
    };
    constexpr Way FROM_ABOVE{
        CameraMark{.place = {.x = -300.0f, .y = 5000.0f, .z = 100.0f}},
        BESIDE,
        CLOSE,
        BEHIND,
    };
    constexpr Way FROM_THE_SIDE{
        CameraMark{
            .place = {.x = 300.0f, .y = 200.0f, .z = 100.0f},
            .target = {.y = 10.0f},
        },
        CameraMark{
            .time = BESIDE.time,
            .place = BESIDE.place,
            .target = {.y = 10.0f},
        },
        CLOSE,
        BEHIND,
    };

  }  // namespace

  math::Orientation Swaying(const math::Orientation& camera, int ticks,
                            const HandHeld& hand) {
    const double time = (ticks + 1) * hand.pace;
    const auto angle = [time](double pace, double most) {
      return static_cast<float>(Sin(time * pace) * most);
    };
    return math::AroundY(angle(hand.yawPace, hand.yaw)) *
           (math::AroundZ(angle(hand.rollPace, hand.roll)) *
            (math::AroundX(angle(1.0, hand.pitch)) * camera));
  }

  Pose FlyByCamera(const Course& course, const Pose& car, int ticks) {
    const Way& way = course.camera == 1 ? FROM_THE_SIDE : FROM_ABOVE;
    const CameraMark mark = AlongMarks(way, ScreenTimeAt(ticks));
    return LookingFrom(mark.place, mark.target, car);
  }

  Pose ResultsCamera(const Pose& car, int ticks) {
    constexpr double PACE = 0.02;
    constexpr double RADIUS = 200.0;
    constexpr double HEIGHT = 100.0;
    const double angle = ScreenTimeAt(ticks) * PACE;
    const Vector3 place =
        car.position +
        ToWorld(VectorOf(Sin(angle) * RADIUS, HEIGHT, Cos(angle) * RADIUS),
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
        VectorOf(radius * Cos(time * 0.01), height, radius * Sin(time * 0.01)),
        {}, car);
    camera.orientation = Swaying(camera.orientation, ticks);
    return camera;
  }

  Pose PowerDownCamera(const Pose& car, int ticks) {
    const double time = ScreenTimeAt(ticks);
    const double radius = (Cos(time * 0.02) + 2.0) * 100.0;
    const double wide = Sin(time * 0.012) + 1.2;
    const double height = (Cos(time * 0.012) + 1.2) * 0.7;
    Pose camera =
        LookingFrom(VectorOf(radius * Cos(time * 0.01) * wide, radius * height,
                             radius * Sin(time * 0.01) * wide),
                    {}, car);
    camera.orientation = Swaying(camera.orientation, ticks);
    return camera;
  }

  Pose GameOverCamera(const Course& course, const Vector3& camera, int ticks) {
    constexpr double DISTANCE = 140.0;
    constexpr float LEFT = 0.9f;
    const Pose sign = PlaceOfStartSign(course);
    const double time = ScreenTimeAt(ticks);
    // On the side of the sign it is on already.
    const bool isPast =
        ToLocal(camera - sign.position, sign.orientation).z >= 0.0f;
    const double sideways = Sin(time * 0.02) * 25.0;
    const Vector3 goal =
        sign.position +
        ToWorld(
            VectorOf(sideways, Cos(time * (isPast ? 0.03 : 0.015)) * 10.0,
                     Sin(time * 0.01) * 30.0 + (isPast ? DISTANCE : -DISTANCE)),
            sign.orientation);
    const Vector3 place = goal + LEFT * (camera - goal);
    return {
        .position = place,
        .orientation =
            math::Facing(ToLocal(place - sign.position, sign.orientation),
                         VectorOf(sideways, Cos(time * 0.015) * 10.0, 0.0)) *
            sign.orientation,
    };
  }

}  // namespace ace::game
