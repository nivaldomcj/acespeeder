#include "game/screens/Easing.hpp"

#include "math/numbers/Trigonometry.hpp"

namespace ace::game {

  double SwingIn(double progress) {
    constexpr double PACE = 1.8;
    constexpr double HALF_TURN = 3.14;
    const double angle = progress * PACE;
    if (angle > HALF_TURN) {
      return 0.0;
    }
    return (HALF_TURN - angle) * (math::Cos(angle) + 0.5) * 2.0 / 3.0;
  }

  double Bounce(double progress) {
    constexpr double FIRST_BOUNCE = 0.08;
    constexpr double NEXT = 0.7;
    // So small that nothing of it can be seen.
    constexpr double LAST_BOUNCE = 1e-6;
    // It starts at the top of the first arc, which is 1 long; each arc is as
    // high as it is long.
    double along = progress + 0.5;
    double arc = 1.0;
    double next = FIRST_BOUNCE;
    while (along >= arc) {
      if (arc < LAST_BOUNCE) {
        return 0.0;
      }
      along -= arc;
      arc = next;
      next *= NEXT;
    }
    const double part = along / arc;
    return 4.0 * part * (1.0 - part) * arc;
  }

  double SlideOpen(double progress) {
    constexpr double QUARTER_TURN = 1.57;
    if (progress > QUARTER_TURN) {
      return 1.0;
    }
    const double sine = math::Sin(QUARTER_TURN - progress);
    return 1.0 - sine * sine;
  }

}  // namespace ace::game
