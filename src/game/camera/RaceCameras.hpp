#pragma once

#include "game/course/Course.hpp"
#include "math/space/Orientation.hpp"
#include "math/space/Pose.hpp"
#include "math/space/Vector3.hpp"

// The cameras of a race that keep nothing from one tick to the next: each is
// where it is so many ticks after it began. ticks count from 0.
namespace ace::game {

  // Comes down to the car as it drives to the start line: from high above
  // it or, on some courses, from beside it. Original: 0x401fd0 and 0x401b80.
  math::Pose FlyByCamera(const Course& course, const math::Pose& car,
                         int ticks);

  // Circles the car under the results. Original: 0x4025a0.
  math::Pose ResultsCamera(const math::Pose& car, int ticks);

  // Circles a car that is falling, above the ground. Original: 0x4028a0.
  math::Pose FallCamera(const math::Pose& car, int ticks);

  // Draws wide circles around a car whose time is out. Original: 0x402ab0.
  math::Pose TimeOutCamera(const math::Pose& car, int ticks);

  // Circles a car without power, and any car the player leaves from the
  // pause. Original: 0x402d80.
  math::Pose PowerDownCamera(const math::Pose& car, int ticks);

  // From where the camera was a tick ago on to the start sign.
  // Original: 0x403060.
  math::Pose GameOverCamera(const Course& course, const math::Vector3& camera,
                            int ticks);

  // Almost every camera sways a little, as if held by hand: about its x axis,
  // and more slowly about the other two.
  struct HandHeld {
    // How fast it sways about x, in radians a tick, and about z and y next to
    // that.
    double pace = 0.03;
    double rollPace = 0.5;
    double yawPace = 0.7;
    // How far about x, z and y, in radians.
    double pitch = 0.2;
    double roll = 0.3;
    double yaw = 0.3;
  };
  math::Orientation Swaying(const math::Orientation& camera, int ticks,
                            const HandHeld& hand = {});

}  // namespace ace::game
