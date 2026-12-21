#include "app/WindowSize.hpp"

#include <catch2/catch_test_macros.hpp>

using ace::app::WindowScale;

TEST_CASE("a window starts as large as everything else, if it fits") {
  // A full HD screen without its taskbar.
  CHECK(WindowScale(1.0f, {.width = 800, .height = 600},
                    {.width = 1920, .height = 1032}) == 1.0f);
  CHECK(WindowScale(1.25f, {.width = 800, .height = 600},
                    {.width = 1920, .height = 1020}) == 1.25f);
  // 1050 pixels would not fit in 1010.
  const float limited = WindowScale(1.75f, {.width = 800, .height = 600},
                                    {.width = 1920, .height = 1010});
  CHECK(limited > 1.4f);
  CHECK(limited * 600 < 1010 - 50);
  // As wide as the screen allows, on one that stands upright.
  CHECK(WindowScale(2.0f, {.width = 800, .height = 600},
                    {.width = 1080, .height = 1900}) *
            800 <
        1080);
  // Never smaller than the original's, also when SDL knows no screen.
  CHECK(WindowScale(1.25f, {.width = 800, .height = 600},
                    {.width = 640, .height = 480}) == 1.0f);
  CHECK(WindowScale(0.0f, {.width = 800, .height = 600}, {}) == 1.0f);
}
