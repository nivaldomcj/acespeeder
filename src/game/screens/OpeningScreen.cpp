#include "game/screens/OpeningScreen.hpp"

#include "game/base/Ticks.hpp"
#include "game/screens/OpeningScene.hpp"

#include <algorithm>

namespace ace::game {

  bool OpeningScreen::Advance(const Controls& controls) {
    constexpr int FIRST_SKIP = 60;
    constexpr int OPENED = 99;
    constexpr int CLOSING = 1280;
    const bool isFirst = time == FIRST;
    // Skipping goes to the last part, not past it.
    if (controls.IsHeld(Control::BUTTON) && time > FIRST_SKIP &&
        time < OPENING_LAST_PART) {
      time = OPENING_LAST_PART;
    }
    const math::Pose place = OpeningCamera(time);
    props.Advance();
    PlaceOpening(props, time, place);
    if (isFirst || time == OPENING_LAST_PART) {
      camera.JumpTo(place);
      props.Cut();
    } else {
      camera.MoveTo(place);
    }
    doors.Advance();
    if (time < OPENED) {
      doors.Open(ScreenTimeAt(std::max(time + 1, 0)));
    } else if (time >= CLOSING) {
      doors.Close(ScreenTimeAt(time + 1 - CLOSING));
    }
    const bool isOver = time > LAST;
    ++time;
    return isOver;
  }

  int OpeningScreen::TicksLeft() const {
    return std::max(LAST - time, 0);
  }

  const Motion& OpeningScreen::Camera() const {
    return camera;
  }

  const Props& OpeningScreen::Models() const {
    return props;
  }

  const Doors& OpeningScreen::DoorsAhead() const {
    return doors;
  }

  math::Vector3 OpeningScreen::Light() const {
    return OpeningLight(time - 1);
  }

  void OpeningScreen::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(time);
    camera.AddTo(fingerprint);
    props.AddTo(fingerprint);
    doors.AddTo(fingerprint);
  }

}  // namespace ace::game
