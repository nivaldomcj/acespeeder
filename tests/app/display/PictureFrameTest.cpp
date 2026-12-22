#include "app/display/PictureFrame.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>

using ace::app::FrameIn;
using ace::app::PictureAspect;
using ace::app::PictureFrame;
using ace::platform::WindowShape;
using ace::render::PixelScale;
using ace::render::SCREEN_ASPECT;
using Catch::Approx;
using Button = ace::platform::Touches::Button;
using Shown = ace::platform::Touches::Shown;

TEST_CASE("a wide picture is as wide as its window, however wide") {
  CHECK(PictureAspect(true, 1920, 1080) == Approx(16.0f / 9.0f));
  CHECK(PictureAspect(true, 2560, 1600) == Approx(1.6f));
  // A phone's, and two screens sold as 21:9.
  CHECK(PictureAspect(true, 2622, 1206) == Approx(2622.0f / 1206.0f));
  CHECK(PictureAspect(true, 2560, 1080) == Approx(2560.0f / 1080.0f));
  CHECK(PictureAspect(true, 3440, 1440) == Approx(3440.0f / 1440.0f));
  // A maximized window on such a screen, a 32:9 screen, and a strip.
  CHECK(PictureAspect(true, 2560, 1018) == Approx(2560.0f / 1018.0f));
  CHECK(PictureAspect(true, 5120, 1440) == Approx(5120.0f / 1440.0f));
  CHECK(PictureAspect(true, 2500, 400) == Approx(6.25f));
}

TEST_CASE("no picture is narrower than the original's") {
  CHECK(PictureAspect(true, 640, 480) == SCREEN_ASPECT);
  CHECK(PictureAspect(true, 834, 1210) == SCREEN_ASPECT);
  CHECK(PictureAspect(true, 0, 0) == SCREEN_ASPECT);
}

TEST_CASE("without the wide picture it has the original's shape") {
  CHECK(PictureAspect(false, 1920, 1080) == SCREEN_ASPECT);
  CHECK(PictureAspect(false, 640, 480) == SCREEN_ASPECT);
}

TEST_CASE("a wide picture has the same units and more of them") {
  const PictureFrame frame = FrameIn(
      true, 1920, 1080, WindowShape{.width = 960.0f, .height = 540.0f}, {});
  CHECK(frame.scale.across == Approx(2.25f));
  CHECK(frame.scale.down == Approx(2.25f));
  // 853 units, the original's 640 in the middle.
  CHECK(frame.room.Left(0.0f, 480.0f) == Approx(-320.0f / 3.0f));
  CHECK(frame.room.Right(0.0f, 480.0f) == Approx(640.0f + 320.0f / 3.0f));
}

TEST_CASE("a phone's camera and round corners take room of a wide picture") {
  // 402 points high: 0.8375 points to a unit.
  constexpr WindowShape PHONE{
      .width = 874.0f,
      .height = 402.0f,
      .left = 62.0f,
      .right = 62.0f,
      .bottom = 21.0f,
  };
  constexpr float UNIT = 402.0f / 480.0f;
  constexpr float MARGIN = (874.0f / UNIT - 640.0f) / 2.0f;
  const PictureFrame wide = FrameIn(true, 2622, 1206, PHONE, {});
  CHECK(wide.room.Left(0.0f, 480.0f) == Approx(40.0f / UNIT - MARGIN));
  CHECK(wide.room.Right(0.0f, 480.0f) ==
        Approx(640.0f + MARGIN - 40.0f / UNIT));
  // The original's shape doesn't reach them.
  const PictureFrame narrow = FrameIn(false, 2622, 1206, PHONE, {});
  CHECK(narrow.room.Left(0.0f, 480.0f) == 0.0f);
  CHECK(narrow.room.Right(0.0f, 480.0f) == 640.0f);
}

TEST_CASE("the room keeps clear of the touch buttons over the picture") {
  constexpr WindowShape TABLET{.width = 1024.0f, .height = 768.0f};
  constexpr std::array BUTTONS{
      Shown{
          .button = Button::VIEW,
          .place = {.left = 20.0f, .top = 20.0f, .size = 44.0f},
      },
      Shown{
          .button = Button::PUSH,
          .place = {.left = 880.0f, .top = 520.0f, .size = 124.0f},
      },
  };
  const PictureFrame frame = FrameIn(true, 2048, 1536, TABLET, BUTTONS);
  CHECK(frame.room.Left(24.0f, 172.0f) == Approx(40.0f));
  CHECK(frame.room.Left(450.0f, 470.0f) == 0.0f);
  CHECK(frame.room.Right(340.0f, 394.0f) == Approx(550.0f));
  CHECK(frame.room.Right(20.0f, 52.0f) == 640.0f);
}
