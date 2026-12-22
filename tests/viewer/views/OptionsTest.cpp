#include "viewer/views/Options.hpp"

#include <catch2/catch_test_macros.hpp>

#include <stdexcept>
#include <string_view>
#include <vector>

using ace::math::Vector3;
using ace::viewer::Options;
using ace::viewer::ReadOptions;

TEST_CASE("the viewer's command line is read") {
  const std::vector<std::string_view> arguments{
      "1-3",
      "--size",
      "800x600",
      "--picture",
      "out.png",
      "--time",
      "12.5",
      "--camera",
      "1,2,3,0,0,2,0,5,1",
      "--machine",
      "5,7,8,9,1,0,0,0,1,0",
  };
  const Options options = ReadOptions(arguments);
  CHECK(options.subject == "1-3");
  CHECK(options.width == 800);
  CHECK(options.height == 600);
  CHECK(options.picture == "out.png");
  CHECK(options.time == 12.5f);
  CHECK(options.camera.has_value());
  const ace::render::Placement camera =
      options.camera.value_or(ace::render::Placement{});
  CHECK(camera.position == Vector3{.x = 1.0f, .y = 2.0f, .z = 3.0f});
  // Its top points as far up as its front allows.
  CHECK(camera.orientation == ace::math::Orientation{});
  CHECK(options.machine == 5);
  CHECK(options.machinePlacement.position.z == 9.0f);
  CHECK(options.machinePlacement.orientation.right == Vector3{.z = -1.0f});
}

TEST_CASE("the viewer can say how it is used") {
  CHECK(ReadOptions(std::vector<std::string_view>{"--help"}).help);
  CHECK_FALSE(ReadOptions({}).help);
}

TEST_CASE("a viewer command line that makes no sense is refused") {
  const std::vector<std::vector<std::string_view>> wrong{
      {"a.x", "b.x"},
      {"--size"},
      {"--size", "640"},
      {"--size", "0x480"},
      {"--size", "640xq"},
      {"--color", "red"},
      {"--camera", "1,2,3"},
      {"--camera", "0,0,0,0,1,0,0,1,0"},
      {"--machine", "9,0,0,0,0,0,1,0,1,0"},
      {"--machine", "1"},
      {"--time", "soon"},
      {"--along", "-1"},
  };
  for (const std::vector<std::string_view>& arguments : wrong) {
    INFO(arguments.front() << " " << arguments.back());
    CHECK_THROWS_AS(ReadOptions(arguments), std::invalid_argument);
  }
}
