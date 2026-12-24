#include "platform/Fingers.hpp"
#include "platform/input/Touches.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using ace::game::Control;
using ace::game::ControlSet;
using ace::platform::Touches;
using ace::platform::TouchLayout;
using ace::tests::Fingers;
using ace::tests::PHONE;
using ace::tests::PICTURE;
using Button = ace::platform::Touches::Button;

namespace {

  bool IsHeld(const Touches& touches, Button button) {
    return std::ranges::any_of(touches.ShownButtons(),
                               [&](const Touches::Shown& shown) {
                                 return shown.button == button && shown.isHeld;
                               });
  }

  bool IsShown(const Touches& touches, Button button) {
    return std::ranges::any_of(
        touches.ShownButtons(),
        [&](const Touches::Shown& shown) { return shown.button == button; });
  }

  constexpr Touches::Use DRIVING{
      .isDriving = true,
      .canPause = true,
      .nextView = Control::VIEW_3,
  };
  constexpr Touches::Use CHOOSING{.goesBack = true};

}  // namespace

TEST_CASE("the left thumb steers and slides over, the right one pushes") {
  Touches touches(true);
  Fingers fingers(touches);
  static_cast<void>(touches.TakeControls(DRIVING));
  const TouchLayout layout = touches.Layout();

  fingers.DownOn(1, layout.steerLeft);
  fingers.DownOn(2, layout.push);
  for (int tick = 0; tick < 3; ++tick) {
    CHECK(touches.TakeControls(DRIVING) ==
          ControlSet{Control::LEFT, Control::BUTTON});
  }
  CHECK(IsHeld(touches, Button::STEER_LEFT));
  CHECK(IsHeld(touches, Button::PUSH));

  // Without being lifted, and then far from any button.
  fingers.Move(1, layout.steerRight.left + 10, 350);
  CHECK(touches.TakeControls(DRIVING) ==
        ControlSet{Control::RIGHT, Control::BUTTON});
  CHECK(!IsHeld(touches, Button::STEER_LEFT));
  fingers.Move(1, 700, 120);
  CHECK(touches.TakeControls(DRIVING) ==
        ControlSet{Control::RIGHT, Control::BUTTON});

  fingers.Up(1, 700, 120);
  CHECK(touches.TakeControls(DRIVING) == ControlSet{Control::BUTTON});
  fingers.UpOn(2, layout.push);
  CHECK(touches.TakeControls(DRIVING) == ControlSet{});
}

TEST_CASE("a race is steered from anywhere on the left, pushed on the right") {
  Touches touches(true);
  Fingers fingers(touches);
  static_cast<void>(touches.TakeControls(DRIVING));
  fingers.Down(1, 2, 250);
  fingers.Down(2, 450, 180);
  CHECK(touches.TakeControls(DRIVING) ==
        ControlSet{Control::LEFT, Control::BUTTON});
}

TEST_CASE("a touch shorter than a tick counts for one") {
  Touches touches(true);
  Fingers fingers(touches);
  static_cast<void>(touches.TakeControls(DRIVING));
  fingers.DownOn(1, touches.Layout().steerRight);
  fingers.UpOn(1, touches.Layout().steerRight);
  CHECK(touches.TakeControls(DRIVING) == ControlSet{Control::RIGHT});
  CHECK(touches.TakeControls(DRIVING) == ControlSet{});
}

TEST_CASE("the corners of a race pause and change the camera, once each") {
  Touches touches(true);
  Fingers fingers(touches);
  static_cast<void>(touches.TakeControls(DRIVING));
  fingers.DownOn(1, touches.Layout().cornerRight);
  CHECK(touches.TakeControls(DRIVING) == ControlSet{Control::BACK});
  CHECK(touches.TakeControls(DRIVING) == ControlSet{});
  fingers.DownOn(2, touches.Layout().cornerLeft);
  CHECK(touches.TakeControls(DRIVING) == ControlSet{Control::VIEW_3});
  CHECK(touches.TakeControls(DRIVING) == ControlSet{});
}

TEST_CASE("elsewhere a swipe is its direction's key and a tap the button") {
  Touches touches(true);
  Fingers fingers(touches);
  struct Known {
    float x;
    float y;
    Control control;
  };
  for (const Known& known : {
           Known{.x = -80, .y = 20, .control = Control::LEFT},
           Known{.x = 80, .y = -20, .control = Control::RIGHT},
           Known{.x = 10, .y = -60, .control = Control::UP},
           Known{.x = -10, .y = 60, .control = Control::DOWN},
       }) {
    fingers.Flick(known.x, known.y);
    CHECK(touches.TakeControls(CHOOSING) == ControlSet{known.control});
    CHECK(touches.TakeControls(CHOOSING) == ControlSet{});
  }

  // For two ticks, which the game over wants. A finger slips a little.
  fingers.Flick(9, -12);
  CHECK(touches.TakeControls(CHOOSING) == ControlSet{Control::BUTTON});
  CHECK(touches.TakeControls(CHOOSING) == ControlSet{Control::BUTTON});
  CHECK(touches.TakeControls(CHOOSING) == ControlSet{});
}

TEST_CASE("a tap on the other answer of a question picks it, and no more") {
  Touches touches(true);
  Fingers fingers(touches);
  const float left = PHONE.width / 2 - 60;
  const float right = PHONE.width / 2 + 60;
  constexpr Touches::Use NO{.goesBack = true, .answer = Control::RIGHT};
  constexpr Touches::Use YES{.goesBack = true, .answer = Control::LEFT};
  static_cast<void>(touches.TakeControls(NO));
  fingers.TapAt(left, 300);
  CHECK(touches.TakeControls(NO) == ControlSet{Control::LEFT});
  CHECK(touches.TakeControls(YES) == ControlSet{});
  fingers.TapAt(right, 300);
  CHECK(touches.TakeControls(YES) == ControlSet{Control::RIGHT});
  CHECK(touches.TakeControls(NO) == ControlSet{});
  // On the one that is chosen it is the button.
  fingers.TapAt(right, 300);
  CHECK(touches.TakeControls(NO) == ControlSet{Control::BUTTON});
  CHECK(touches.TakeControls(NO) == ControlSet{Control::BUTTON});
  static_cast<void>(touches.TakeControls(YES));
  fingers.TapAt(left, 300);
  CHECK(touches.TakeControls(YES) == ControlSet{Control::BUTTON});
  static_cast<void>(touches.TakeControls(YES));
  // A swipe goes by its direction, wherever it is.
  fingers.Flick(80, 0);
  CHECK(touches.TakeControls(YES) == ControlSet{Control::RIGHT});
}

TEST_CASE("a swipe whose finger stays is a held key, after a while") {
  Touches touches(true);
  Fingers fingers(touches);
  fingers.Down(1, 400, 200);
  fingers.Move(1, 470, 200);
  int held = 0;
  for (int tick = 0; tick < 30; ++tick) {
    held += touches.TakeControls(CHOOSING).Has(Control::RIGHT) ? 1 : 0;
  }
  // Once at first, then from half a second on.
  CHECK(held == 1 + 15);

  // It turns around without being lifted, and is no tap in the end.
  fingers.Move(1, 420, 200);
  CHECK(touches.TakeControls(CHOOSING) == ControlSet{Control::LEFT});
  fingers.Up(1, 420, 200);
  CHECK(touches.TakeControls(CHOOSING) == ControlSet{});
}

TEST_CASE("the corner goes back where there is a way back") {
  Touches touches(true);
  Fingers fingers(touches);
  static_cast<void>(touches.TakeControls(CHOOSING));
  fingers.DownOn(1, touches.Layout().cornerLeft);
  fingers.UpOn(1, touches.Layout().cornerLeft);
  CHECK(touches.TakeControls(CHOOSING) == ControlSet{Control::BACK});
  CHECK(touches.TakeControls({}) == ControlSet{});
  // A tap like any other on the title page.
  fingers.DownOn(1, touches.Layout().cornerLeft);
  fingers.UpOn(1, touches.Layout().cornerLeft);
  CHECK(touches.TakeControls({}) == ControlSet{Control::BUTTON});
}

TEST_CASE("a thumb still down from the race does nothing after it") {
  Touches touches(true);
  Fingers fingers(touches);
  static_cast<void>(touches.TakeControls(DRIVING));
  const TouchLayout layout = touches.Layout();
  fingers.DownOn(1, layout.push);
  CHECK(touches.TakeControls(DRIVING) == ControlSet{Control::BUTTON});
  CHECK(touches.TakeControls({}) == ControlSet{});
  fingers.UpOn(1, layout.push);
  CHECK(touches.TakeControls({}) == ControlSet{});
  // Nor does a tap reach into the race that it goes on with.
  fingers.Tap();
  CHECK(touches.TakeControls({}) == ControlSet{Control::BUTTON});
  CHECK(touches.TakeControls(DRIVING) == ControlSet{});
}

TEST_CASE("thumbs that wait for the race drive it, but don't pause it") {
  Touches touches(true);
  Fingers fingers(touches);
  const TouchLayout layout = touches.Layout();
  fingers.DownOn(1, layout.push);
  fingers.DownOn(2, layout.steerLeft);
  fingers.DownOn(3, layout.cornerRight);
  CHECK(touches.TakeControls({}) == ControlSet{});
  CHECK(touches.TakeControls(DRIVING) ==
        ControlSet{Control::BUTTON, Control::LEFT});
}

TEST_CASE("the buttons are a race's as soon as it goes on") {
  Touches touches(true);
  Fingers fingers(touches);
  CHECK(touches.TakeControls(CHOOSING) == ControlSet{});
  fingers.DownOn(1, touches.Layout().push);
  CHECK(!IsShown(touches, Button::PUSH));
  // Before the next tick takes its controls: a picture can come first.
  touches.SetUse(DRIVING);
  CHECK(IsShown(touches, Button::PUSH));
  CHECK(IsHeld(touches, Button::PUSH));
  CHECK(touches.TakeControls(DRIVING) == ControlSet{Control::BUTTON});
}

TEST_CASE("fingers that are taken away leave nothing held") {
  Touches touches(true);
  Fingers fingers(touches);
  static_cast<void>(touches.TakeControls(DRIVING));
  fingers.DownOn(1, touches.Layout().push);
  SECTION("the system takes the touch") {
    static_cast<void>(touches.TakeControls(DRIVING));
    fingers.Cancel(1, 800, 300);
  }
  SECTION("the app goes to the background") {
    SDL_Event event{};
    event.type = SDL_EVENT_WILL_ENTER_BACKGROUND;
    touches.HandleEvent(event);
  }
  SECTION("the window becomes another") {
    touches.SetWindow({.width = 500, .height = 500}, PICTURE);
  }
  CHECK(touches.TakeControls(DRIVING) == ControlSet{});
}

TEST_CASE("a swipe the system takes is no tap") {
  Touches touches(true);
  Fingers fingers(touches);
  fingers.Down(1, 400, 390);
  fingers.Cancel(1, 400, 390);
  CHECK(touches.TakeControls({}) == ControlSet{});
}

TEST_CASE("in the fly-by no pause is in the corner, only the thumb's push") {
  constexpr Touches::Use FLY_BY{.isDriving = true};
  Touches touches(true);
  Fingers fingers(touches);
  static_cast<void>(touches.TakeControls(FLY_BY));
  CHECK(!IsShown(touches, Button::PAUSE));
  fingers.DownOn(1, touches.Layout().cornerRight);
  CHECK(touches.TakeControls(FLY_BY) == ControlSet{Control::BUTTON});
  // And it goes on pushing when the race comes.
  CHECK(touches.TakeControls(DRIVING) == ControlSet{Control::BUTTON});
  CHECK(touches.TakeControls(DRIVING) == ControlSet{Control::BUTTON});
  CHECK(IsShown(touches, Button::PAUSE));
  CHECK(!IsHeld(touches, Button::PAUSE));
}

TEST_CASE("the buttons show while touch is what the player uses") {
  Touches touches(false);
  Fingers fingers(touches);
  static_cast<void>(touches.TakeControls(DRIVING));
  CHECK(touches.ShownButtons().empty());
  CHECK(!touches.IsInUse());
  fingers.Tap();
  CHECK(!touches.ShownButtons().empty());
  CHECK(touches.IsInUse());

  SDL_Event event{};
  SECTION("until a key") {
    event.type = SDL_EVENT_KEY_DOWN;
  }
  SECTION("until a gamepad's button") {
    event.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
  }
  SECTION("until its stick") {
    event.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    event.gaxis.value = -30'000;
  }
  touches.HandleEvent(event);
  CHECK(touches.ShownButtons().empty());
  CHECK(!touches.IsInUse());

  // A phone's own way back is no keyboard.
  fingers.Tap();
  event = {};
  event.type = SDL_EVENT_KEY_DOWN;
  event.key.scancode = SDL_SCANCODE_AC_BACK;
  touches.HandleEvent(event);
  CHECK(!touches.ShownButtons().empty());

  // A stick that only trembles is not used.
  event = {};
  event.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
  event.gaxis.value = 900;
  touches.HandleEvent(event);
  CHECK(!touches.ShownButtons().empty());
}
