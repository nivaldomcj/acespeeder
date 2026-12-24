#include "assets/formats/Model.hpp"
#include "render/course/SkyTop.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <vector>

using ace::assets::Model;
using ace::assets::ModelCorner;
using ace::render::Color;
using ace::render::DivideSky;
using ace::render::Vertex;
using Catch::Approx;

namespace {

  constexpr Color GREY{.red = 0.5f, .green = 0.5f, .blue = 0.5f};

  ModelCorner At(float x, float y, float z) {
    return {
        .position = {.x = x, .y = y, .z = z},
        .normal = {.y = -1.0f},
        .u = 3.0f,
        .v = 0.25f,
    };
  }

  // A wall that stands on the ground, one that leans on it and a lid.
  Model MadeSky() {
    return {
        .materials = {{.color = GREY}},
        .triangles =
            {
                {.corners = {At(-1, 0, 0), At(0, 0.5f, 0.8f), At(1, 0, 0)}},
                {
                    .corners =
                        {
                            At(0, 0.45f, 0.85f),
                            At(-0.5f, 0.85f, 0.2f),
                            At(0.5f, 0.85f, 0.2f),
                        },
                },
                {
                    .corners =
                        {
                            At(-0.5f, 0.85f, 0.2f),
                            At(0, 0.85f, -0.5f),
                            At(0.5f, 0.85f, 0.2f),
                        },
                },
            },
    };
  }

}  // namespace

TEST_CASE("the sky is divided into what is around and what is above") {
  const auto [around, above] = DivideSky(MadeSky());
  REQUIRE(around.size() == 3);
  REQUIRE(above.size() == 6);
  // Around it is as it was, its texture's places from the top edge.
  CHECK(around.at(1).position == At(0, 0.5f, 0.8f).position);
  CHECK(around.at(1).u == 3.0f);
  CHECK(around.at(1).v == 0.75f);
  CHECK(above.at(1).position == At(-0.5f, 0.85f, 0.2f).position);
  for (const std::vector<Vertex>& part : {around, above}) {
    for (const Vertex& corner : part) {
      CHECK(corner.color == GREY);
      CHECK(corner.normal.y == -1.0f);
    }
  }
}

TEST_CASE("the picture above lies flat on the sky, as seen from high above") {
  const auto [around, above] = DivideSky(MadeSky());
  for (const Vertex& corner : above) {
    // Its middle is straight above, and it reaches 0.9 of the sky's radius
    // to each side.
    CHECK(corner.u == Approx(0.5f + corner.position.x / 1.8f));
    CHECK(corner.v == Approx(0.5f + corner.position.z / 1.8f));
    CHECK(corner.u > 0.0f);
    CHECK(corner.v < 1.0f);
  }
}
