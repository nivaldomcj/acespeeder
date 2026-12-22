#pragma once

namespace ace::assets {

  // From 0 to 1 for what a screen can show; light can go beyond.
  struct Color {
    float red = 0.0f;
    float green = 0.0f;
    float blue = 0.0f;

    bool operator==(const Color&) const = default;
  };

}  // namespace ace::assets
