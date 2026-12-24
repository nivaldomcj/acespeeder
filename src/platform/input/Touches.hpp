#pragma once

#include "game/base/Controls.hpp"
#include "platform/input/TouchLayout.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace ace::platform {

  // Fingers on the screen work the game, next to the keyboard and the
  // gamepads. In a race the left half of the screen steers, towards the side
  // of the two arrows' middle the finger is on, and can slide over to; the
  // right half pushes; the upper corners change the camera and pause.
  // Everywhere else a swipe is a press of its direction's key, which is held
  // when the finger stays a while, and a tap one of the button; at a question
  // with an answer on each side only on the chosen answer's side, while on the
  // other it picks that one.
  class Touches {
  public:
    // What fingers do on the screen the game is on.
    struct Use {
      // Drive, or else swipe and tap.
      bool isDriving = false;
      // In a race that can be paused now.
      bool canPause = false;
      // Where there is a way back, which the left corner goes.
      bool goesBack = false;
      // At such a question, the side of the chosen answer: LEFT or RIGHT.
      std::optional<game::Control> answer;
      // What the camera's corner picks in a race.
      game::Control nextView = game::Control::VIEW_1;

      bool operator==(const Use&) const = default;
    };

    enum class Button : std::uint8_t {
      STEER_LEFT,
      STEER_RIGHT,
      PUSH,
      PAUSE,
      VIEW,
      BACK,
    };

    // isFirst: whether the player is expected to use touch.
    explicit Touches(bool isFirst);

    // Whenever the window is another, or the game's picture in it, which is
    // so many times wider than high.
    void SetWindow(const WindowShape& newShape, float newAspect);

    void HandleEvent(const SDL_Event& event);

    // What touch does from now on, and so which buttons there are. After a
    // race what its fingers hold counts no more, so a thumb that still pushes
    // at the finish skips nothing; thumbs that are there before a race drive
    // it.
    void SetUse(const Use& newUse);

    // The controls for the next tick, as Keyboard's, in this use.
    game::ControlSet TakeControls(const Use& newUse);

    // A button of the screen the game is on.
    struct Shown {
      Button button = Button::PUSH;
      ButtonPlace place;
      bool isHeld = false;
    };
    // Whether a finger is in the upper left corner, where a button can stand.
    // Never before SetWindow has told where that is.
    [[nodiscard]] bool IsInUpperLeft(const SDL_TouchFingerEvent& finger) const;

    // Whether the player uses touch, or is expected to: not once something
    // else has been used.
    [[nodiscard]] bool IsInUse() const;
    // None while they don't.
    [[nodiscard]] std::vector<Shown> ShownButtons() const;
    [[nodiscard]] const TouchLayout& Layout() const;

  private:
    struct Place {
      float x = 0.0f;
      float y = 0.0f;
    };
    struct Finger {
      // What it does; nothing once it is spent.
      enum class Part : std::uint8_t { SPENT, STEER, BUTTON, SWIPE };
      Part part = Part::SPENT;
      // Of a button.
      Button button = Button::PUSH;
      Place now;
      // Where the swipe is counted from, and what it has become.
      Place from;
      std::optional<game::Control> direction;
      int heldTicks = 0;
    };

    [[nodiscard]] Place PlaceOf(const SDL_TouchFingerEvent& finger) const;
    // Which button stands in the corner that a finger is in.
    [[nodiscard]] std::optional<Button> CornerAt(const Place& place) const;
    [[nodiscard]] std::optional<Button> LeftCorner() const;
    [[nodiscard]] std::optional<Button> RightCorner() const;
    [[nodiscard]] Finger Begin(const Place& place) const;
    [[nodiscard]] bool IsHeld(Button button) const;
    [[nodiscard]] game::Control SteerOf(const Finger& finger) const;
    void Press(const Finger& finger);
    void Swipe(Finger& finger);
    void Lift(const Finger& finger);
    void SpendAll();
    // Takes the fingers that are down for the thumbs of a race.
    void PlaceThumbs();

    bool isInUse;
    WindowShape shape;
    float aspect = 0.0f;
    TouchLayout layout;
    Use use;
    std::map<SDL_FingerID, Finger> fingers;
    game::ControlSet tapped;
    // How many ticks more the button is held for a tap.
    int tapTicks = 0;
  };

}  // namespace ace::platform
