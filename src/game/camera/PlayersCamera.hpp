#pragma once

#include "game/base/Controls.hpp"
#include "game/base/Fingerprint.hpp"
#include "game/car/CarState.hpp"
#include "game/course/Course.hpp"
#include "math/space/Orientation.hpp"
#include "math/space/Pose.hpp"

namespace ace::game {

  // The camera the player drives with. It hangs behind the car, at one of
  // the four distances F1 to F4 pick, and follows it as if on a spring: it
  // turns after the car, looks a little ahead of it, falls back on pads,
  // jumps and ramps, and sways in the bends. Original: 0x4012d0.
  class PlayersCamera {
  public:
    // At rest behind a car, as far as this view is. The second is the one
    // every race of the original starts with.
    explicit PlayersCamera(const CarState& car, int view = 1);

    // One tick. The car has moved; ticks: on the screen's clock.
    void Advance(const Course& course, const CarState& car,
                 const Controls& controls, int ticks);

    // Takes the view the player picks, if any. It counts from the next
    // tick on.
    void PickView(const Controls& controls);

    // Goes on from where another camera was. Original: 0x402420.
    void GoOnFrom(const math::Pose& camera, const CarState& car);

    [[nodiscard]] const math::Pose& Place() const;
    // Which of the four views, from 0 for the nearest.
    [[nodiscard]] int PickedView() const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    // From where it is now, at a point ahead of the car and above it.
    [[nodiscard]] math::Orientation LookAhead(const math::Pose& car) const;

    int view;
    // How far behind the car it is now.
    float distance = 0.0f;
    // Which way the car lies from it. At rest that is where the car points,
    // turned down by the view's pitch.
    math::Orientation frame;
    math::Pose place;
  };

}  // namespace ace::game
