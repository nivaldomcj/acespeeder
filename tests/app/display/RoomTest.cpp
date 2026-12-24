#include "app/display/Room.hpp"

#include <catch2/catch_test_macros.hpp>

using ace::app::Room;
using ace::render::Rectangle;

TEST_CASE("a picture of the original's shape has the original's room") {
  const Room room;
  CHECK(room.Left(0.0f, 480.0f) == 0.0f);
  CHECK(room.Right(0.0f, 480.0f) == 640.0f);
}

TEST_CASE("the room ends at a button only where the button is") {
  // One in the upper left corner, one low on the right.
  const Room room(-100.0f, 740.0f,
                  {
                      {
                          .left = -80.0f,
                          .top = 20.0f,
                          .right = -30.0f,
                          .bottom = 70.0f,
                      },
                      {
                          .left = 600.0f,
                          .top = 300.0f,
                          .right = 720.0f,
                          .bottom = 420.0f,
                      },
                  });
  CHECK(room.Left(24.0f, 172.0f) == -30.0f);
  CHECK(room.Right(24.0f, 172.0f) == 740.0f);
  // Just under it.
  CHECK(room.Left(70.0f, 172.0f) == -100.0f);
  CHECK(room.Left(340.0f, 394.0f) == -100.0f);
  CHECK(room.Right(340.0f, 394.0f) == 600.0f);
  CHECK(room.Right(420.0f, 460.0f) == 740.0f);
}

TEST_CASE("a button beside the picture takes none of its room") {
  const Room room(0.0f, 640.0f,
                  {
                      {.left = -90.0f, .right = -40.0f, .bottom = 50.0f},
                      {.left = 700.0f, .right = 750.0f, .bottom = 50.0f},
                  });
  CHECK(room.Left(20.0f, 40.0f) == 0.0f);
  CHECK(room.Right(20.0f, 40.0f) == 640.0f);
}

TEST_CASE("a part of the display goes beside the buttons, or else above") {
  constexpr Rectangle ARROWS{
      .left = -60.0f,
      .top = 330.0f,
      .right = 200.0f,
      .bottom = 455.0f,
  };
  constexpr Rectangle LOW_LEFT{
      .left = 20.0f,
      .top = 450.0f,
      .right = 160.0f,
      .bottom = 470.0f,
  };
  constexpr Rectangle LOW_RIGHT{
      .left = 536.0f,
      .top = 365.0f,
      .right = 620.0f,
      .bottom = 449.0f,
  };
  // Without buttons, only as far to the sides as the picture goes.
  const Room empty(-80.0f, 720.0f);
  CHECK(
      empty.AtLeft(LOW_LEFT) ==
      Rectangle{.left = -60.0f, .top = 450.0f, .right = 80.0f, .bottom = 470});
  CHECK(
      empty.AtRight(LOW_RIGHT) ==
      Rectangle{.left = 616.0f, .top = 365.0f, .right = 700.0f, .bottom = 449});
  CHECK(empty.Above(LOW_LEFT) == LOW_LEFT);

  // Between the arrows and the push button, where that is wide enough.
  const Room wide(-80.0f, 720.0f,
                  {
                      ARROWS,
                      {
                          .left = 540.0f,
                          .top = 300.0f,
                          .right = 700.0f,
                          .bottom = 460.0f,
                      },
                  });
  CHECK(
      wide.AtLeft(LOW_LEFT) ==
      Rectangle{.left = 220.0f, .top = 450.0f, .right = 360.0f, .bottom = 470});
  CHECK(
      wide.AtRight(LOW_RIGHT) ==
      Rectangle{.left = 436.0f, .top = 365.0f, .right = 520.0f, .bottom = 449});

  // Else at the picture's side, above the buttons that are there.
  const Room narrow(-80.0f, 720.0f,
                    {
                        ARROWS,
                        {
                            .left = 330.0f,
                            .top = 300.0f,
                            .right = 700.0f,
                            .bottom = 460.0f,
                        },
                    });
  CHECK(
      narrow.AtLeft(LOW_LEFT) ==
      Rectangle{.left = -60.0f, .top = 310.0f, .right = 80.0f, .bottom = 330});
  const Room tiny(-80.0f, 720.0f,
                  {
                      ARROWS,
                      {
                          .left = 280.0f,
                          .top = 300.0f,
                          .right = 700.0f,
                          .bottom = 460.0f,
                      },
                  });
  CHECK(
      tiny.AtRight(LOW_RIGHT) ==
      Rectangle{.left = 616.0f, .top = 216.0f, .right = 700.0f, .bottom = 300});
}

TEST_CASE("a place can be taken as if by a button") {
  constexpr Rectangle PLACE{
      .left = 500.0f,
      .top = 100.0f,
      .right = 600.0f,
      .bottom = 200.0f,
  };
  const Room room(0.0f, 640.0f);
  CHECK(room.IsFree(PLACE));
  CHECK(!room.Without(PLACE).IsFree(PLACE));
  CHECK(room.Without(PLACE).Right(120.0f, 140.0f) == 500.0f);
  // One only touches the other.
  constexpr Rectangle BESIDE{
      .left = 400.0f,
      .top = 100.0f,
      .right = 500.0f,
      .bottom = 200.0f,
  };
  CHECK(room.Without(PLACE).IsFree(BESIDE));
}

TEST_CASE("what stays in the middle goes above a button that covers it") {
  constexpr Rectangle PLACE{
      .left = 415.0f,
      .top = 340.0f,
      .right = 525.0f,
      .bottom = 364.0f,
  };
  const Rectangle beside{
      .left = 525.0f,
      .top = 300.0f,
      .right = 640.0f,
      .bottom = 460.0f,
  };
  CHECK(Room(0.0f, 640.0f, {beside}).Above(PLACE) == PLACE);
  Rectangle over = beside;
  over.left = 500.0f;
  const Rectangle raised{
      .left = 415.0f,
      .top = 276.0f,
      .right = 525.0f,
      .bottom = 300.0f,
  };
  CHECK(Room(0.0f, 640.0f, {over}).Above(PLACE) == raised);
  // Above both of two, whichever comes first.
  constexpr Rectangle HIGHER{
      .left = 400.0f,
      .top = 250.0f,
      .right = 440.0f,
      .bottom = 290.0f,
  };
  const Room first(0.0f, 640.0f, {over, HIGHER});
  const Room second(0.0f, 640.0f, {HIGHER, over});
  for (const Room& room : {first, second}) {
    CHECK(room.Above(PLACE).bottom == 250.0f);
    CHECK(room.Above(PLACE).top == 226.0f);
  }
}
