#pragma once

namespace ace::platform {

  // A window, in its own units, and how far from its edges something can
  // be covered: by the camera, the round corners or the system's bar.
  struct WindowShape {
    float width = 0.0f;
    float height = 0.0f;
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;

    bool operator==(const WindowShape&) const = default;
  };

  // Where a button stands in a window.
  struct ButtonPlace {
    float left = 0.0f;
    float top = 0.0f;
    float size = 0.0f;

    bool operator==(const ButtonPlace&) const = default;
  };

  // Where the touch buttons stand: low, under the thumbs. On a phone they
  // are beside the game's picture, where it leaves the screen black; on a
  // screen of the picture's own shape they lie over it.
  struct TouchLayout {
    ButtonPlace steerLeft;
    ButtonPlace steerRight;
    ButtonPlace push;
    // In the upper corners.
    ButtonPlace cornerLeft;
    ButtonPlace cornerRight;

    bool operator==(const TouchLayout&) const = default;
  };

  // aspect: how many times wider than high the game's picture is.
  TouchLayout LayOutButtons(const WindowShape& window, float aspect);

}  // namespace ace::platform
