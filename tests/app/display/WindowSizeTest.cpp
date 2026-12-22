#include "app/display/WindowSize.hpp"

#include <catch2/catch_test_macros.hpp>

#include <optional>

using ace::app::FitInto;
using ace::app::OwnSizeOf;
using ace::app::WindowScale;
using ace::game::WindowSize;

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

TEST_CASE("a picked size is as wide as the picture") {
  const auto size = [](int picked, bool isWide) {
    return ace::app::SizeOf(
        {.chosenScreenSize = picked, .widePicture = isWide});
  };
  CHECK(size(0, false) == WindowSize{.width = 320, .height = 240});
  CHECK(size(1, false) == WindowSize{.width = 640, .height = 480});
  CHECK(size(2, false) == WindowSize{.width = 800, .height = 600});
  // 16:9, as high as the others.
  CHECK(size(0, true) == WindowSize{.width = 427, .height = 240});
  CHECK(size(1, true) == WindowSize{.width = 853, .height = 480});
  CHECK(size(2, true) == WindowSize{.width = 1067, .height = 600});
}

TEST_CASE("a window's own size fits the screen it opens on") {
  constexpr WindowSize SIZE{.width = 1800, .height = 1000};
  CHECK(FitInto(SIZE, {.width = 2560, .height = 1040}) == SIZE);
  CHECK(FitInto(SIZE, {.width = 1440, .height = 860}) ==
        WindowSize{.width = 1440, .height = 860});
  CHECK(FitInto(SIZE, {.width = 1920, .height = 900}) ==
        WindowSize{.width = 1800, .height = 900});
  // SDL knows no screen.
  CHECK(FitInto(SIZE, {}) == SIZE);
}

TEST_CASE("a window has a size of its own unless it is the picked one") {
  constexpr WindowSize PICKED{.width = 853, .height = 480};
  constexpr WindowSize OTHER{.width = 2560, .height = 1040};
  CHECK(OwnSizeOf(PICKED, false, PICKED) == std::nullopt);
  CHECK(OwnSizeOf(OTHER, false, PICKED) == OTHER);
  // Maximized or in fullscreen, whatever size that is.
  CHECK(OwnSizeOf(OTHER, true, PICKED) == OTHER);
  CHECK(OwnSizeOf(PICKED, true, PICKED) == PICKED);
}

TEST_CASE("the window does what the settings page changes, and no more") {
  using ace::app::ChangeBetween;
  using ace::app::WindowChange;
  using ace::game::Options;
  constexpr WindowSize OWN{.width = 2560, .height = 1040};
  const Options window;
  Options full;
  full.fullscreen = true;
  full.ownSize = OWN;
  Options maximized;
  maximized.ownSize = OWN;
  CHECK(ChangeBetween(window, window) == WindowChange::NONE);
  Options other = window;
  other.music = false;
  other.vibration = false;
  other.startsMaximized = true;
  CHECK(ChangeBetween(window, other) == WindowChange::NONE);

  other = window;
  other.fullscreen = true;
  CHECK(ChangeBetween(window, other) == WindowChange::FULLSCREEN);
  // Only its row: back to the window as it was.
  other = full;
  other.fullscreen = false;
  CHECK(ChangeBetween(full, other) == WindowChange::WINDOW);

  // The picked size, from the next one, from maximized and from fullscreen.
  other = window;
  other.chosenScreenSize = 2;
  CHECK(ChangeBetween(window, other) == WindowChange::PICKED_SIZE);
  CHECK(ChangeBetween(maximized, window) == WindowChange::PICKED_SIZE);
  CHECK(ChangeBetween(full, window) == WindowChange::PICKED_SIZE);

  // A picked size has the picture's shape; any other stays.
  for (const Options& before : {window, maximized, full}) {
    other = before;
    other.widePicture = false;
    CHECK(ChangeBetween(before, other) ==
          (before.ownSize ? WindowChange::NONE : WindowChange::PICKED_SIZE));
  }
}
