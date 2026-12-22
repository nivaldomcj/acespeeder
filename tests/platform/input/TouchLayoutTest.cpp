#include "platform/input/TouchLayout.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_all.hpp>

#include <algorithm>
#include <array>
#include <string_view>

using ace::platform::ButtonPlace;
using ace::platform::LayOutButtons;
using ace::platform::TouchLayout;
using ace::platform::WindowShape;

namespace {

  constexpr float ASPECT = 4.0f / 3.0f;

  struct Screen {
    std::string_view name;
    WindowShape window;
    // Whether the picture leaves room beside it.
    bool hasRoom = false;
  };

  constexpr std::array SCREENS{
      Screen{
          .name = "a large phone",
          .window =
              {
                  .width = 956,
                  .height = 440,
                  .left = 62,
                  .right = 62,
                  .bottom = 21,
              },
          .hasRoom = true,
      },
      Screen{
          .name = "a phone",
          .window =
              {
                  .width = 874,
                  .height = 402,
                  .left = 62,
                  .right = 62,
                  .bottom = 21,
              },
          .hasRoom = true,
      },
      Screen{
          .name = "an old phone, 16:9",
          .window = {.width = 667, .height = 375},
      },
      Screen{
          .name = "a tablet",
          .window = {.width = 1210, .height = 834, .top = 32, .bottom = 20},
      },
      Screen{
          .name = "a tablet's upright window",
          .window = {.width = 417, .height = 1210, .top = 32, .bottom = 20},
      },
      Screen{
          .name = "a small window",
          .window = {.width = 375, .height = 375, .top = 32},
      },
  };

  bool Overlap(const ButtonPlace& one, const ButtonPlace& other) {
    return one.left < other.left + other.size &&
           other.left < one.left + one.size &&
           one.top < other.top + other.size && other.top < one.top + one.size;
  }

}  // namespace

TEST_CASE("the touch buttons fit every screen, under the thumbs") {
  const Screen& screen = GENERATE(from_range(SCREENS));
  // The original's picture, and one as wide as the screen.
  const bool isWide = GENERATE(false, true);
  CAPTURE(screen.name, isWide);
  const WindowShape& window = screen.window;
  const float aspect =
      isWide ? std::max(window.width / window.height, ASPECT) : ASPECT;
  const TouchLayout layout = LayOutButtons(window, aspect);
  const std::array buttons{
      layout.steerLeft,  layout.steerRight,  layout.push,
      layout.cornerLeft, layout.cornerRight,
  };
  for (std::size_t i = 0; i < buttons.size(); ++i) {
    CAPTURE(i);
    const ButtonPlace& button = buttons.at(i);
    // Apple's smallest for a finger.
    CHECK(button.size >= 44.0f);
    CHECK(button.left >= std::max(window.left - 22.0f, 20.0f));
    CHECK(button.left + button.size <=
          window.width - std::max(window.right - 22.0f, 20.0f));
    CHECK(button.top >= window.top);
    CHECK(button.top + button.size <= window.height - window.bottom);
    for (std::size_t j = 0; j < i; ++j) {
      CHECK(!Overlap(button, buttons.at(j)));
    }
  }
  // The left thumb's are on the left half, the right one's on the right.
  CHECK(layout.steerRight.left + layout.steerRight.size <= window.width / 2);
  CHECK(layout.push.left >= window.width / 2);
}

TEST_CASE("in an upright window the thumbs' buttons stand below the picture") {
  constexpr WindowShape UPRIGHT{.width = 834, .height = 1210, .bottom = 20};
  const TouchLayout layout = LayOutButtons(UPRIGHT, ASPECT);
  const float pictureEnd = (UPRIGHT.height + UPRIGHT.width / ASPECT) / 2.0f;
  CHECK(layout.push.top >= pictureEnd);
  CHECK(layout.steerLeft.top >= pictureEnd);
}

TEST_CASE("on a phone the buttons stand beside the game's picture") {
  for (const Screen& screen : SCREENS) {
    if (!screen.hasRoom) {
      continue;
    }
    CAPTURE(screen.name);
    const float beside =
        (screen.window.width - screen.window.height * ASPECT) / 2.0f;
    const TouchLayout layout = LayOutButtons(screen.window, ASPECT);
    // All but the second arrow's last bit.
    CHECK(layout.steerRight.left + layout.steerRight.size <= beside + 8.0f);
    CHECK(layout.push.left >= screen.window.width - beside);
  }
}
