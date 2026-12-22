#include "app/display/Room.hpp"

#include <catch2/catch_test_macros.hpp>

using ace::app::Room;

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
