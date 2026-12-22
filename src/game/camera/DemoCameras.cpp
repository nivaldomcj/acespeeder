#include "game/camera/DemoCameras.hpp"

#include "math/numbers/Trigonometry.hpp"
#include "math/space/Orientation.hpp"
#include "math/space/Vector3.hpp"

#include <algorithm>
#include <cmath>

namespace ace::game {

  namespace {

    using math::Pose;
    using math::Vector3;

    constexpr double TURN = 6.28;
    // The circles and the tunnel go around once in so long.
    constexpr double ROUND = 300.0;

    // Looks at the sign from a circle around it.
    Pose Circle(const Pose& sign, double time, double radius, double height) {
      const double angle = time / ROUND * -TURN;
      const Vector3 place = math::VectorOf(math::Sin(angle) * radius, height,
                                           math::Cos(angle) * radius);
      return LookingFrom(place, {}, sign);
    }

  }  // namespace

  Pose DemoFlightCamera(double time) {
    constexpr double LENGTH = 1500.0;
    constexpr Vector3 FROM{.x = 50'000.0f, .y = 200.0f, .z = 30'000.0f};
    constexpr Vector3 TOWARDS{.x = 30'000.0f, .y = 200.0f, .z = 6000.0f};
    constexpr Vector3 TO{.x = 15'000.0f, .y = 3200.0f, .z = 3000.0f};
    constexpr float HIGHER = 100.0f;
    const double part = time / LENGTH;
    // It sets off slowly.
    const Vector3 path = Curve(FROM, TOWARDS, TO, part * part);
    const Vector3 ahead{
        .x = path.x - 600.0f,
        .y = 100.0f,
        .z = path.z - 360.0f,
    };
    const auto lean = static_cast<float>(math::Sin(part * -10.0));
    return {
        .position = {.x = path.x, .y = path.y + HIGHER, .z = path.z},
        .orientation = math::AroundZ(lean) * math::Facing(path, ahead),
    };
  }

  Pose DemoSignCamera(const Pose& sign, double time) {
    const double left = 1.0 - time / ROUND;
    return Circle(sign, time, left * 2000.0 + 50.0, left * 800.0);
  }

  Pose DemoTunnelCamera(const Pose& sign, double time) {
    const double away = time / ROUND * 500.0;
    return Circle(sign, time, std::min(away + 50.0, 200.0),
                  std::min(away, 100.0));
  }

  Pose TurningSign(const Pose& sign, double time) {
    constexpr double HALF_TURN = 3.14;
    return {
        .position = sign.position,
        .orientation =
            math::AroundY(static_cast<float>(time / ROUND * HALF_TURN)) *
            sign.orientation,
    };
  }

  Pose RushingTunnel(const Pose& sign, double time) {
    constexpr double AHEAD = 10'000.0;
    // After so much it looks the same again.
    constexpr double PATTERN = 8000.0;
    const double part = time / ROUND;
    const double place = std::fmod((1.0 - part) * AHEAD, PATTERN);
    return ToWorld(
        {
            .position = {.z = static_cast<float>(place)},
            .orientation = math::AroundZ(static_cast<float>(part * TURN)),
        },
        sign);
  }

}  // namespace ace::game
