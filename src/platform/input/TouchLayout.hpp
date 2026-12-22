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

  // The safe area keeps clear of more than the round corners need: so many
  // points of it can be used.
  constexpr float SPARE_EDGE = 22.0f;

  // Where a button stands in a window.
  struct ButtonPlace {
    float left = 0.0f;
    float top = 0.0f;
    float size = 0.0f;

    bool operator==(const ButtonPlace&) const = default;
  };

  // Where the touch buttons stand: low, under the thumbs. They lie over the
  // game's picture, or beside a 4:3 one on a phone, where it leaves the
  // screen black.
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
