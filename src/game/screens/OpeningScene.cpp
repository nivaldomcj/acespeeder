#include "game/screens/OpeningScene.hpp"

#include "game/camera/CameraMarks.hpp"
#include "math/numbers/Trigonometry.hpp"
#include "math/space/Orientation.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace ace::game {

  namespace {

    using math::Cos;
    using math::Pose;
    using math::Sin;
    using math::Vector3;
    using math::VectorOf;

    constexpr double TURN = 6.28;

    // The initials fly backwards along this direction, by so much a tick, and
    // the camera flies with them.
    constexpr float COURSE = 0.25f;
    constexpr double SPEED = -80.0;

    // How far along a stretch of the clock a moment is, from 0 to 1.
    double PartOf(double time, double from, double to) {
      return (time - from) / (to - from);
    }

    // Where the camera is and what it looks at, in the initials' own
    // directions and seen from them.
    struct View {
      Vector3 place;
      Vector3 target;
      // How far it leans to the side.
      double lean = 0.0;
    };

    // The straight stretches: the camera goes from one mark to the next.
    constexpr std::array<CameraMark, 6> MARKS{
        CameraMark{
            .time = 150.0,
            .place = {.x = -200.0f, .y = 250.0f, .z = -100.0f},
            .target = {.x = -200.0f, .z = -600.0f},
        },
        CameraMark{
            .time = 200.0,
            .place = {.x = -200.0f, .y = 100.0f, .z = -100.0f},
            .target = {.x = -250.0f, .y = 100.0f},
        },
        CameraMark{
            .time = 350.0,
            .place = {.x = 250.0f, .y = 150.0f, .z = -120.0f},
            .target = {.x = 200.0f, .y = 120.0f},
        },
        CameraMark{
            .time = 450.0,
            .place = {.x = 20.0f, .y = 80.0f, .z = -230.0f},
            .target = {.x = -50.0f, .y = 80.0f},
        },
        CameraMark{
            .time = 500.0,
            .place = {.x = -80.0f, .y = 80.0f, .z = 250.0f},
            .target = {.y = 120.0f, .z = 100.0f},
        },
        CameraMark{
            .time = 550.0,
            .place = {.x = 500.0f, .y = 100.0f},
            .target = {.y = 100.0f},
        },
    };
    constexpr Vector3 MIDDLE{.y = 100.0f};

    // Down out of the sky, rolling over once.
    View Dive(int time) {
      const double part = PartOf(time, 0, MARKS.front().time);
      const Vector3 place = Curve({.x = 10'000.0f, .y = 4200.0f, .z = 6000.0f},
                                  {.x = 3000.0f, .y = 200.0f, .z = 1000.0f},
                                  MARKS.front().place, part);
      return {
          .place = place,
          .target = {.x = place.x, .z = place.z - 500.0f},
          .lean = part * TURN,
      };
    }

    View AlongTheMarks(int time) {
      const CameraMark mark = AlongMarks(MARKS, time);
      return {.place = mark.place, .target = mark.target};
    }

    // On a circle around the initials.
    Vector3 Around(double angle, double radius, double height) {
      return VectorOf(Cos(angle) * radius, height, Sin(angle) * radius);
    }

    View Circles(int time) {
      constexpr double QUARTER = 1.57;
      constexpr double HALF = 3.14;
      if (time < 700) {
        const double part = PartOf(time, 550, 700);
        const double angle = part * -TURN;
        return {
            .place = Around(angle, (part + 1.0) * 500.0, part * 700.0 + 100.0),
            .target = MIDDLE,
            .lean = angle,
        };
      }
      if (time < 750) {
        const double part = PartOf(time, 700, 750);
        return {
            .place = Around(part * -QUARTER, 1000.0 - part * 800.0,
                            800.0 - part * 700.0),
            .target = MIDDLE,
        };
      }
      if (time < 850) {
        const double angle = PartOf(time, 750, 850) * HALF;
        return {
            .place = Around(-QUARTER - angle, 200.0, 100.0),
            .target = MIDDLE,
            .lean = Sin(angle) * -1.2,
        };
      }
      const double part = PartOf(time, 850, 1050);
      const double late = std::max(part - 0.5, 0.0);
      return {
          .place =
              Around(-4.71 - part * TURN, part * 250.0 + 200.0 + late * 4000.0,
                     std::min(part, 0.5) * 400.0 + 100.0),
          .target = MIDDLE,
      };
    }

    // Through between the initials and up behind them.
    View Through(int time) {
      constexpr Vector3 BELOW{.y = -400.0f, .z = -300.0f};
      const double part = PartOf(time, 1050, OPENING_LAST_PART);
      return {
          .place = Curve({.y = 300.0f, .z = 2450.0f}, BELOW,
                         {.y = 1000.0f, .z = -500.0f}, part),
          .target =
              Curve(MIDDLE, BELOW, {.y = 1200.0f, .z = -550.0f}, part + 0.01),
          .lean = Sin(part * 5.0) * 0.5,
      };
    }

    View ViewAt(int time) {
      if (time < MARKS.front().time) {
        return Dive(time);
      }
      if (time < MARKS.back().time) {
        return AlongTheMarks(time);
      }
      return time < 1050 ? Circles(time) : Through(time);
    }

    // How far the initials have flown.
    Vector3 Flown(int time) {
      return VectorOf(Sin(COURSE) * time * SPEED, 0.0,
                      Cos(COURSE) * time * SPEED);
    }

    // It goes along with the camera in steps as long as its pattern, so that
    // it seems to have no end.
    Vector3 GroundUnder(const Vector3& camera) {
      constexpr float PATTERN = 2500.0f;
      return {
          .x = std::trunc(camera.x / PATTERN) * PATTERN,
          .z = std::trunc(camera.z / PATTERN) * PATTERN,
      };
    }

    void PlaceFlying(Props& props, int time) {
      constexpr float APART = 120.0f;
      constexpr int FIRST_SEEN = 150;
      // Half a turn from the way they fly.
      const math::Orientation facing = math::AroundY(3.39f);
      const auto initial = [&](PropKind kind, float side, float front) {
        return Prop{
            .kind = kind,
            .pose =
                {
                    .position = Flown(time) +
                                ToWorld({.x = side, .y = MIDDLE.y}, facing),
                    .orientation =
                        {
                            .right = front * facing.right,
                            .up = facing.up,
                            .forward = front * facing.forward,
                        },
                },
        };
      };
      if (time + 1 >= FIRST_SEEN) {
        props.Put(initial(PropKind::LETTER_T, APART, 1.0f));
        props.Put(initial(PropKind::LETTER_N, -APART, -1.0f));
      }
    }

    void PlaceStanding(Props& props, int time) {
      constexpr int STANDING = 1200;
      constexpr int WORD = 1209;
      constexpr double TUMBLE = 2.5;
      const double left = std::max(1.0 - PartOf(time, 1150, STANDING), 0.0);
      const auto angle = static_cast<float>(left * TUMBLE);
      props.Put({
          .kind = PropKind::LETTER_T,
          .pose =
              {
                  .position = {.x = -120.0f, .y = -100.0f},
                  .orientation = math::AroundX(angle),
              },
      });
      props.Put({
          .kind = PropKind::LETTER_N,
          .pose =
              {
                  .position = VectorOf(120.0, -100.0, left * -200.0),
                  .orientation = math::AroundX(-angle),
              },
      });
      if (time > WORD) {
        // It comes in from the right, ever more slowly.
        const double rest = std::max(1.0 - PartOf(time, STANDING, 1250), 0.0);
        const double right = rest * rest * rest * 1200.0;
        props.Put({
            .kind = PropKind::PRODUCTION,
            .pose = {.position = VectorOf(right, 100.0, 0.0)},
        });
      }
    }

  }  // namespace

  math::Pose OpeningCamera(int time) {
    if (time >= OPENING_LAST_PART) {
      // Back from the standing initials, until they are straight ahead.
      const double part = std::min(PartOf(time, OPENING_LAST_PART, 1200), 1.0);
      const double away = part * 600.0 + 100.0;
      const double angle = (1.0 - part) * -0.77;
      const Vector3 place =
          VectorOf(Sin(angle) * away, 0.0, Cos(angle) * -away);
      return {.position = place, .orientation = math::Facing(place, {})};
    }
    const View view = ViewAt(time);
    Pose camera = LookingFrom(view.place, view.target,
                              {
                                  .position = Flown(time),
                                  .orientation = math::AroundY(COURSE),
                              });
    camera.orientation =
        math::AroundZ(static_cast<float>(view.lean)) * camera.orientation;
    return camera;
  }

  void PlaceOpening(Props& props, int time, const math::Pose& camera) {
    if (time >= OPENING_LAST_PART) {
      PlaceStanding(props, time);
      return;
    }
    PlaceFlying(props, time);
    props.Put({
        .kind = PropKind::OPENING_GROUND,
        .pose = {.position = GroundUnder(camera.position)},
        .jumps = true,
    });
  }

  math::Vector3 OpeningLight(int time) {
    constexpr Vector3 LAMP{.x = -60.0f, .y = 60.0f, .z = -150.0f};
    if (time < OPENING_LAST_PART) {
      return {.x = 0.8f, .y = -0.6f};
    }
    // Where it shines: around once, and back to the middle.
    const double left = std::clamp(1.0 - PartOf(time, 1200, 1280), 0.0, 1.0);
    const double part = 1.0 - left * left;
    const Vector3 target =
        VectorOf(Sin(part * TURN) * 300.0, Sin(part * 3.28) * 150.0, 0.0);
    return Normalized(target - LAMP);
  }

}  // namespace ace::game
