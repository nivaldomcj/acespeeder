#include "assets/formats/Picture.hpp"
#include "game/MadeCourse.hpp"
#include "render/course/SkyMirror.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <vector>

using ace::assets::Picture;
using ace::game::Course;
using ace::game::RoadKind;
using ace::math::Vector3;
using ace::render::Color;
using ace::render::MirroredSky;
using ace::render::SkyOver;
using ace::render::SkyPart;
using ace::render::Vertex;

namespace {

  using Pixel = std::array<int, 3>;

  constexpr Pixel RED{250, 0, 0};
  constexpr Pixel GREEN{0, 250, 0};
  constexpr Pixel BLUE{0, 0, 250};
  constexpr Pixel YELLOW{250, 250, 0};
  constexpr Pixel WHITE{250, 250, 250};
  constexpr Vector3 AS_MADE{.x = 1.0f, .y = 1.0f, .z = 1.0f};

  // A picture whose lower rows, which come first, have one color and whose
  // upper ones another.
  Picture Halves(const Pixel& low, const Pixel& high, std::size_t size = 32) {
    Picture picture{.width = size, .height = size};
    for (std::size_t i = 0; i < size * size; ++i) {
      for (const int value : i < size * size / 2 ? low : high) {
        picture.pixels.push_back(static_cast<std::uint8_t>(value));
      }
      picture.pixels.push_back(255);
    }
    return picture;
  }

  Picture Even(const Pixel& pixel) {
    return Halves(pixel, pixel);
  }

  // One side of a box around the middle, from the ground to 1 above it, or
  // the lid on it. v is 0 at a side's foot.
  std::vector<Vertex> Side(const Vector3& middle, const Vector3& across) {
    const auto corner = [&](float u, float v) {
      const Vector3 up{.y = 1.0f};
      const Vector3 along = Cross(middle, across);
      const Vector3 place =
          middle.y > 0.0f
              ? middle + (2.0f * u - 1.0f) * across + (2.0f * v - 1.0f) * along
              : middle + (2.0f * u - 1.0f) * across + v * up;
      return Vertex{.position = place, .u = u, .v = v};
    };
    return {
        corner(0, 0), corner(0, 1), corner(1, 1),
        corner(0, 0), corner(1, 1), corner(1, 0),
    };
  }

  // A box of a sky, with a color on each side.
  struct Box {
    std::array<Picture, 5> pictures;
    std::array<std::vector<Vertex>, 5> sides{
        Side({.x = 1.0f}, {.z = 1.0f}), Side({.x = -1.0f}, {.z = 1.0f}),
        Side({.z = 1.0f}, {.x = 1.0f}), Side({.z = -1.0f}, {.x = 1.0f}),
        Side({.y = 1.0f}, {.x = 1.0f}),
    };

    [[nodiscard]] Picture Mirrored(const Vector3& scale = AS_MADE,
                                   const Color& horizon = {},
                                   const Color& ground = {}) const {
      std::array<SkyPart, 5> parts;
      for (std::size_t i = 0; i < parts.size(); ++i) {
        parts.at(i) = {.corners = sides.at(i), .picture = &pictures.at(i)};
      }
      return MirroredSky(parts, scale, horizon, ground);
    }
  };

  Box Colored() {
    return {
        .pictures =
            {
                Even(RED),
                Even(GREEN),
                Even(BLUE),
                Even(YELLOW),
                Even(WHITE),
            },
    };
  }

  // What the round picture shows for something that lies this way.
  Pixel Towards(const Picture& round, const Vector3& way) {
    const Vector3 one = Normalized(way);
    // The sine of half the angle from straight above.
    const float away = std::sqrt(0.5f - 0.5f * one.y);
    const float across = std::hypot(one.x, one.z);
    const auto at = [&](float part, std::size_t size) {
      const float aside = across > 0.0f ? away * part / across : away;
      const float place = 0.5f + 0.5f * aside;
      return std::min(
          static_cast<std::size_t>(place * static_cast<float>(size)), size - 1);
    };
    const std::size_t first =
        (at(one.z, round.height) * round.width + at(one.x, round.width)) *
        Picture::BYTES_PER_PIXEL;
    return {
        round.pixels.at(first),
        round.pixels.at(first + 1),
        round.pixels.at(first + 2),
    };
  }

  bool Near(const Pixel& a, const Pixel& b, int tolerance = 6) {
    return std::ranges::equal(a, b, [&](int left, int right) {
      return std::abs(left - right) <= tolerance;
    });
  }

  // As bright as can be, for that is what the brightest becomes.
  constexpr int FULL = 255;

}  // namespace

TEST_CASE("the round picture shows each side of the sky where it is") {
  const Picture round = Colored().Mirrored();
  CHECK(round.width == round.height);
  // The middle is what is straight above.
  CHECK(Near(Towards(round, {.y = 1.0f}), {FULL, FULL, FULL}));
  CHECK(Near(Towards(round, {.x = 1.0f, .y = 0.5f}), {FULL, 0, 0}));
  CHECK(Near(Towards(round, {.x = -1.0f, .y = 0.5f}), {0, FULL, 0}));
  CHECK(Near(Towards(round, {.y = 0.5f, .z = 1.0f}), {0, 0, FULL}));
  CHECK(Near(Towards(round, {.y = 0.5f, .z = -1.0f}), {FULL, FULL, 0}));
}

TEST_CASE("a sky's picture stands upright, as high as the sky is drawn") {
  Box box = Colored();
  box.pictures.front() = Halves(BLUE, RED);
  // The side goes up to 45 degrees, and its middle is at 27.
  const Picture round = box.Mirrored();
  CHECK(Near(Towards(round, {.x = 1.0f, .y = 0.25f}), {0, 0, FULL}));
  CHECK(Near(Towards(round, {.x = 1.0f, .y = 0.75f}), {FULL, 0, 0}));
  CHECK(Near(Towards(round, {.x = 1.0f, .y = 1.5f}), {FULL, FULL, FULL}));
  // Twice as high, all of it is higher.
  const Picture higher = box.Mirrored({.x = 1.0f, .y = 2.0f, .z = 1.0f});
  CHECK(Near(Towards(higher, {.x = 1.0f, .y = 0.75f}), {0, 0, FULL}));
  CHECK(Near(Towards(higher, {.x = 1.0f, .y = 1.5f}), {FULL, 0, 0}));
}

TEST_CASE("below the sky is its horizon, and then the ground") {
  const Picture round =
      Colored().Mirrored(AS_MADE, {.red = 1.0f}, {.green = 1.0f});
  constexpr std::array<Vector3, 3> DOWN{
      {{.y = -1.0f}, {.x = 1.0f, .y = -1.0f}, {.y = -0.5f, .z = -1.0f}},
  };
  for (const Vector3& way : DOWN) {
    CHECK(Near(Towards(round, way), {0, FULL, 0}));
  }
  // Halfway between them, and nowhere a step.
  const Pixel between = Towards(round, {.y = -0.12f, .z = 1.0f});
  CHECK(between.at(0) > 40);
  CHECK(between.at(1) > 40);
  // Outside of the circle too, where a smaller size of it reads.
  CHECK(Near({round.pixels.at(0), round.pixels.at(1), round.pixels.at(2)},
             {0, FULL, 0}));
}

TEST_CASE("a dark sky shows as much as a bright one") {
  const auto of = [](int part) {
    const Pixel dark{100 / part, 60 / part, 0};
    const Pixel bright{200 / part, 200 / part, 200 / part};
    const Picture side = Even(dark);
    return Box{.pictures = {side, side, side, side, Even(bright)}}.Mirrored();
  };
  const Picture day = of(1);
  const Picture night = of(4);
  for (const Vector3& way : {Vector3{.y = 1.0f}, Vector3{.x = 1, .y = 0.5f}}) {
    CHECK(Near(Towards(day, way), Towards(night, way)));
  }
  CHECK(Near(Towards(day, {.y = 1.0f}), {FULL, FULL, FULL}));
  // Half as bright is a quarter, for lights stand out more than in a picture.
  CHECK(Near(Towards(day, {.x = 1.0f, .y = 0.5f}), {64, 38, 0}));
}

TEST_CASE("a black sky mirrors as black") {
  const Picture black = Even({0, 0, 0});
  const Picture round =
      Box{.pictures = {black, black, black, black, black}}.Mirrored();
  CHECK(Near(Towards(round, {.y = 1.0f}), {0, 0, 0}, 0));
}

TEST_CASE("large pictures of a sky give the same as small ones") {
  Box box = Colored();
  box.pictures.front() = Halves(BLUE, RED, 32);
  const Picture small = box.Mirrored();
  box.pictures.front() = Halves(BLUE, RED, 1024);
  const Picture large = box.Mirrored();
  for (const float up : {0.2f, 0.35f, 0.65f, 0.8f}) {
    const Vector3 way{.x = 1.0f, .y = up, .z = 0.1f};
    CHECK(Near(Towards(small, way), Towards(large, way)));
  }
}

namespace {

  // The place on the middle of the road, so far along a segment.
  Vector3 On(const Course& course, int segment, float along) {
    const auto at = static_cast<std::size_t>(segment);
    return Curve(course.segments.at(at).start, course.segments.at(at).control,
                 course.segments.at(at + 1).start, along);
  }

  Course WithTunnels(const std::vector<std::size_t>& tunnels) {
    Course ring = ace::tests::WideRing();
    for (const std::size_t tunnel : tunnels) {
      ace::tests::SetKind(ring.segments.at(tunnel), RoadKind::TUNNEL);
    }
    return ring;
  }

}  // namespace

TEST_CASE("there is no sky over a machine in a tunnel") {
  // Also through more than one segment, and where the ring begins anew.
  const auto tunnels =
      GENERATE(std::vector<std::size_t>{1}, std::vector<std::size_t>{1, 2},
               std::vector<std::size_t>{3, 0});
  const Course course = WithTunnels(tunnels);
  constexpr int SEGMENTS = 4;
  constexpr int STEPS = 1000;
  float last = SkyOver(course, SEGMENTS - 1, On(course, SEGMENTS - 1, 1.0f));
  for (int i = 0; i < SEGMENTS * STEPS; ++i) {
    const int segment = i / STEPS;
    const float along = static_cast<float>(i % STEPS) / STEPS;
    CAPTURE(segment, along);
    const float over = SkyOver(course, segment, On(course, segment, along));
    const bool isTunnel =
        std::ranges::count(tunnels, static_cast<std::size_t>(segment)) > 0;
    if (!isTunnel) {
      CHECK(over == 1.0f);
    }
    if (isTunnel && along > 0.3f && along < 0.7f) {
      CHECK(over == 0.0f);
    }
    // Some five units a step: never a jump, also not at the mouths.
    CHECK(std::abs(over - last) < 0.03f);
    last = over;
  }
}

TEST_CASE("a course that is all tunnel has no sky") {
  const Course course = WithTunnels({0, 1, 2, 3});
  CHECK(SkyOver(course, 0, On(course, 0, 0.0f)) == 0.0f);
  CHECK(SkyOver(course, 3, On(course, 3, 0.9f)) == 0.0f);
}

TEST_CASE("a machine beside the middle of the road enters as the others do") {
  const Course course = WithTunnels({1});
  // Where the tunnel begins, the road goes towards x.
  const Vector3 mouth = On(course, 1, 0.0f);
  const float middle = SkyOver(course, 1, mouth + Vector3{.x = 200.0f});
  CHECK(middle > 0.1f);
  CHECK(middle < 0.9f);
  CHECK(SkyOver(course, 1, mouth + Vector3{.x = 200.0f, .z = 140.0f}) ==
        middle);
  // The picture is a little behind the game: it is still outside.
  CHECK(SkyOver(course, 1, mouth + Vector3{.x = -30.0f, .z = 140.0f}) == 1.0f);
}
