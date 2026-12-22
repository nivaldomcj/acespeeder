#include "game/screens/CourseDemoScreen.hpp"

#include "game/base/Random.hpp"
#include "game/base/Ticks.hpp"
#include "game/camera/DemoCameras.hpp"
#include "game/camera/RaceCameras.hpp"
#include "game/car/Grid.hpp"
#include "game/course/Road.hpp"

#include <array>

namespace ace::game {

  namespace {

    // How long the parts last, on the screen's clock.
    constexpr double FLIGHT_TIME = 1500.0;
    constexpr double DRIVE_TIME = 1200.0;
    constexpr double SIGN_TIME = 300.0;
    constexpr double DOORS_FROM = 300.0;
    constexpr double TUNNEL_TIME = 400.0;
    constexpr double CLOSING_TIME = 100.0;

  }  // namespace

  CourseDemoScreen::CourseDemoScreen(const Course& course, std::uint64_t seed)
      : car(DemoCar(course)),
        playersCamera(car.State()),
        signPlace(PlaceOfStartSign(course)) {
    Random random(seed);
    dressing = DressCourse(course, random);
  }

  bool CourseDemoScreen::Advance(const Course& course,
                                 const Controls& controls) {
    if (controls.IsPressed(Control::BUTTON) && part != Part::TUNNEL &&
        part != Part::CLOSING) {
      GoTo(Part::CLOSING);
    }
    shown = part;
    sounds = {};
    props.Advance();
    doors.Advance();
    const double time = ScreenTimeAt(partTicks);
    bool isOver = false;
    switch (part) {
      case Part::FLIGHT:
        if (time < FLIGHT_TIME) {
          Show(View::FLIGHT, DemoFlightCamera(time));
          doors.Open(time);
        } else {
          playersCamera.GoOnFrom(camera.Now(), car.State());
          GoTo(Part::DRIVE);
        }
        break;
      case Part::DRIVE:
        if (time < DRIVE_TIME) {
          Drive(course, controls);
        } else {
          GoTo(Part::SIGN);
        }
        break;
      case Part::SIGN:
        if (time < SIGN_TIME) {
          turnedSign = TurningSign(signPlace, time);
          Show(View::SIGN, DemoSignCamera(signPlace, time));
        } else {
          GoTo(Part::TUNNEL);
        }
        break;
      case Part::TUNNEL:
        turnedSign = TurningSign(signPlace, time);
        Show(View::SIGN, DemoTunnelCamera(signPlace, time));
        ShowTunnel(time);
        if (time > DOORS_FROM) {
          doors.Close(time - DOORS_FROM);
        }
        isOver = time > TUNNEL_TIME;
        break;
      case Part::CLOSING:
        Drive(course, controls);
        doors.Close(time);
        isOver = time > CLOSING_TIME;
        break;
    }
    if (turnedSign) {
      props.Put({.kind = PropKind::START_SIGN, .pose = *turnedSign});
    }
    ++partTicks;
    ++ticks;
    return isOver;
  }

  void CourseDemoScreen::GoTo(Part next) {
    part = next;
    partTicks = 0;
    // For this tick the picture stays as it is.
    camera.MoveTo(camera.Now());
  }

  void CourseDemoScreen::Show(View next, const math::Pose& place) {
    if (next == view) {
      camera.MoveTo(place);
    } else {
      camera.JumpTo(place);
    }
    view = next;
  }

  void CourseDemoScreen::Drive(const Course& course, const Controls& controls) {
    constexpr HandHeld HAND{
        .pace = 0.04,
        .rollPace = 1.2,
        .yawPace = 0.7,
        .pitch = 0.4,
        .roll = 0.4,
        .yaw = 0.6,
    };
    // The keys only make it lean, as in the original.
    const CarEvents events =
        car.Advance(course, {
                                .left = controls.IsHeld(Control::LEFT),
                                .right = controls.IsHeld(Control::RIGHT),
                            });
    sounds.Start(events);
    playersCamera.Advance(course, car.State(), controls, partTicks);
    math::Pose place = playersCamera.Place();
    place.orientation = Swaying(place.orientation, swayTicks, HAND);
    ++swayTicks;
    Show(View::PLAYER, place);
  }

  void CourseDemoScreen::ShowTunnel(double time) {
    // Farther than it moves in a tick.
    constexpr float LEAP = 1000.0f;
    const math::Pose place = RushingTunnel(signPlace, time);
    props.Put({
        .kind = PropKind::TUNNEL,
        .pose = place,
        // Its pattern begins again.
        .jumps = Length(place.position - tunnelPlace) > LEAP,
    });
    tunnelPlace = place.position;
  }

  int CourseDemoScreen::Ticks() const {
    return ticks;
  }

  CourseDemoScreen::Part CourseDemoScreen::CurrentPart() const {
    return part;
  }

  CourseDemoScreen::Part CourseDemoScreen::ShownPart() const {
    return shown;
  }

  std::optional<CourseDemoScreen::Credit> CourseDemoScreen::CreditShown()
      const {
    struct Span {
      Credit credit = Credit::DIRECTOR;
      double from = 0.0;
    };
    constexpr double LENGTH = 230.0;
    constexpr std::array<Span, 4> SPANS{
        Span{.credit = Credit::DIRECTOR, .from = 50.0},
        Span{.credit = Credit::GRAPHICS, .from = 310.0},
        Span{.credit = Credit::SOUND, .from = 570.0},
        Span{.credit = Credit::MUSIC, .from = 830.0},
    };
    if (part != Part::FLIGHT) {
      return std::nullopt;
    }
    const double time = ScreenTimeAt(partTicks);
    for (const Span& span : SPANS) {
      if (time >= span.from && time < span.from + LENGTH) {
        return span.credit;
      }
    }
    return std::nullopt;
  }

  std::optional<float> CourseDemoScreen::NameShown(float tickPart) const {
    constexpr float FROM = 1100.0f;
    constexpr float TO = 1450.0f;
    const float time = TicksAt(partTicks, tickPart) * SCREEN_TIME_PER_TICK;
    if (shown != Part::FLIGHT || time < FROM || time >= TO) {
      return std::nullopt;
    }
    return (time - FROM) / (TO - FROM);
  }

  const Motion& CourseDemoScreen::Camera() const {
    return camera;
  }

  const Car& CourseDemoScreen::PlayersCar() const {
    return car;
  }

  const Props& CourseDemoScreen::Models() const {
    return props;
  }

  const Doors& CourseDemoScreen::DoorsAhead() const {
    return doors;
  }

  const CourseDressing& CourseDemoScreen::Dressing() const {
    return dressing;
  }

  const TickSounds& CourseDemoScreen::Sounds() const {
    return sounds;
  }

  void CourseDemoScreen::AddTo(Fingerprint& fingerprint) const {
    dressing.AddTo(fingerprint);
    fingerprint.Add(ticks);
    fingerprint.Add(static_cast<int>(part));
    fingerprint.Add(static_cast<int>(shown));
    fingerprint.Add(partTicks);
    car.AddTo(fingerprint);
    playersCamera.AddTo(fingerprint);
    fingerprint.Add(swayTicks);
    fingerprint.Add(static_cast<int>(view));
    camera.AddTo(fingerprint);
    fingerprint.Add(turnedSign.value_or(signPlace));
    fingerprint.Add(tunnelPlace);
    props.AddTo(fingerprint);
    doors.AddTo(fingerprint);
  }

}  // namespace ace::game
