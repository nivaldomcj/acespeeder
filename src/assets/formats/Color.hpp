#pragma once

namespace ace::assets {

  // From 0 to 1 for what a screen can show; light can go beyond.
  struct Color {
    float red = 0.0f;
    float green = 0.0f;
    float blue = 0.0f;

    bool operator==(const Color&) const = default;
  };

  // The grey that looks as light as a color.
  constexpr Color GreyOf(const Color& color) {
    const float light =
        0.299f * color.red + 0.587f * color.green + 0.114f * color.blue;
    return {.red = light, .green = light, .blue = light};
  }

}  // namespace ace::assets
