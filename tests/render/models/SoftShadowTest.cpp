#include "render/models/SoftShadow.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>

using ace::assets::Model;
using ace::assets::ModelTriangle;
using ace::assets::Picture;
using ace::math::Vector3;
using ace::render::SOFT_SHADOW_REACH;
using ace::render::SoftShadowOf;

namespace {

  ModelTriangle Triangle(const Vector3& a, const Vector3& b, const Vector3& c) {
    return {.corners = {{{.position = a}, {.position = b}, {.position = c}}}};
  }

  // Two units wide, two and a half long: one of its triangles runs the other
  // way round.
  Model Plate() {
    constexpr Vector3 NEAR_LEFT{.x = -1.0f, .z = -1.0f};
    constexpr Vector3 NEAR_RIGHT{.x = 1.0f, .z = -1.0f};
    constexpr Vector3 FAR_LEFT{.x = -1.0f, .z = 1.5f};
    constexpr Vector3 FAR_RIGHT{.x = 1.0f, .z = 1.5f};
    return {
        .triangles =
            {
                Triangle(NEAR_LEFT, FAR_LEFT, FAR_RIGHT),
                Triangle(NEAR_LEFT, FAR_RIGHT, NEAR_RIGHT),
                Triangle(NEAR_RIGHT, FAR_RIGHT, NEAR_LEFT),
            },
    };
  }

  // How much light is gone at a place of the model, from 0 to 255.
  int DarkAt(const Picture& picture, float x, float z) {
    const auto pixel = [](float place, std::size_t size) {
      return static_cast<std::size_t>((place / SOFT_SHADOW_REACH + 1.0f) /
                                      2.0f * static_cast<float>(size));
    };
    return picture.pixels.at(
        (pixel(z, picture.height) * picture.width + pixel(x, picture.width)) *
        Picture::BYTES_PER_PIXEL);
  }

}  // namespace

TEST_CASE("a soft shadow is dark under the machine and has no edge") {
  const Picture picture = SoftShadowOf(Plate());
  CHECK(DarkAt(picture, 0.0f, 0.2f) > 200);
  // It gets less from the middle outwards, in small steps.
  int last = DarkAt(picture, 0.0f, 0.2f);
  int most = 0;
  constexpr int STEPS = 64;
  for (int step = 0; step < STEPS; ++step) {
    const float x = SOFT_SHADOW_REACH * static_cast<float>(step) / STEPS;
    const int here = DarkAt(picture, x, 0.2f);
    CHECK(here <= last);
    most = std::max(most, last - here);
    last = here;
  }
  CHECK(most < 40);
  // It is longer to the front, as the model is.
  CHECK(DarkAt(picture, 0.0f, 1.4f) > DarkAt(picture, 0.0f, -1.4f) + 50);
}

TEST_CASE("a soft shadow ends within its picture") {
  // Or the texture, which repeats, would show its edge on the road.
  const Picture picture = SoftShadowOf(Plate());
  for (std::size_t i = 0; i < picture.width; ++i) {
    const std::size_t last = picture.width - 1;
    for (const std::size_t at : {
             i,
             last * picture.width + i,
             i * picture.width,
             i * picture.width + last,
         }) {
      REQUIRE(picture.pixels.at(at * Picture::BYTES_PER_PIXEL) <= 1);
    }
  }
  CHECK(SoftShadowOf({}).pixels.at(0) == 0);
}
