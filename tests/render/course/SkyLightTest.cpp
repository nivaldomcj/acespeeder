#include "PlayerFiles.hpp"
#include "assets/formats/Model.hpp"
#include "assets/formats/Picture.hpp"
#include "render/course/SkyLight.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

using ace::assets::Model;
using ace::assets::ModelCorner;
using ace::assets::ModelTriangle;
using ace::assets::Picture;
using ace::math::Vector3;
using ace::render::Color;
using ace::render::Light;
using ace::render::LightsOf;
using ace::render::SkyLights;
using Catch::Approx;

namespace {

  using Pixel = std::array<std::uint8_t, 3>;

  constexpr std::size_t SIZE = 256;
  constexpr Vector3 DOWN{.y = -1.0f};

  // A picture whose pixels are the ones a function of row and column gives.
  // A sky has its lowest row first, and its lowest ten are black.
  Picture Made(const std::function<Pixel(std::size_t, std::size_t)>& pixelAt) {
    Picture picture{.width = SIZE, .height = SIZE};
    for (std::size_t y = 0; y < SIZE; ++y) {
      for (std::size_t x = 0; x < SIZE; ++x) {
        const Pixel pixel = y < 10 ? Pixel{} : pixelAt(y, x);
        picture.pixels.insert(picture.pixels.end(), pixel.begin(), pixel.end());
        picture.pixels.push_back(255);
      }
    }
    return picture;
  }

  Picture Even(const Pixel& pixel) {
    return Made([&](std::size_t, std::size_t) { return pixel; });
  }

  // A dark sky that is bright around one place.
  Picture BrightAt(std::size_t row, std::size_t column) {
    return Made([=](std::size_t y, std::size_t x) {
      const auto apart = [](std::size_t a, std::size_t b) {
        return a < b ? b - a : a - b;
      };
      const std::size_t across = apart(x, column);
      const bool isBright =
          apart(y, row) < 12 && std::min(across, SIZE - across) < 12;
      return isBright ? Pixel{250, 250, 250} : Pixel{30, 30, 30};
    });
  }

  const Picture& Ground() {
    static const Picture GROUND = Even({80, 80, 80});
    return GROUND;
  }

  float BrightnessOf(const Color& color) {
    return GreyOf(color).red;
  }

  // What a surface that looks this way gets of a light.
  Color On(const Light& light, const Vector3& front) {
    const Color& far = front.y > 0.0f ? light.above : light.below;
    const float part = std::abs(front.y);
    const float facing = std::max(0.0f, -Dot(front, light.direction));
    const auto mixed = [&](float Color::* of) {
      return (1.0f - part) * light.around.*of + part * far.*of +
             facing * light.color.*of;
    };
    return {
        .red = mixed(&Color::red),
        .green = mixed(&Color::green),
        .blue = mixed(&Color::blue),
    };
  }

  constexpr Vector3 UP{.y = 1.0f};

  // The game's own sky, one of three with the same shape.
  Model GameSky() {
    const auto files = ace::tests::GameFiles("sky1.x");
    const auto& [name, content] = *files.begin();
    return ace::assets::ReadModel(std::string(content.begin(), content.end()),
                                  name);
  }

  // The way from the viewer to where the sky shows this place of its picture,
  // the one of the four that lies nearest to a direction.
  Vector3 WhereSkyShows(const Model& sky, float row, float column,
                        const Vector3& nearest) {
    constexpr int PARTS = 60;
    constexpr float NEAR = 0.015f;
    float best = -2.0f;
    Vector3 way;
    for (const ModelTriangle& triangle : sky.triangles) {
      const auto& [a, b, c] = triangle.corners;
      for (int i = 0; i <= PARTS; ++i) {
        for (int j = 0; i + j <= PARTS; ++j) {
          const float toB = static_cast<float>(i) / PARTS;
          const float toC = static_cast<float>(j) / PARTS;
          const auto at = [&](auto part) {
            return (1.0f - toB - toC) * part(a) + toB * part(b) + toC * part(c);
          };
          const float u = at([](const ModelCorner& at) { return at.u; });
          const float v = at([](const ModelCorner& at) { return at.v; });
          const float across = u - std::floor(u) - column;
          const float up = 1.0f - v - row;
          const float away = std::hypot(across - std::round(across), up);
          const Vector3 place =
              at([](const ModelCorner& at) { return at.position; });
          // As the game draws it: lower than wide.
          const Vector3 there = Normalized(
              Vector3{.x = place.x, .y = 0.625f * place.y, .z = place.z});
          if (away < NEAR && Dot(there, nearest) > best) {
            best = Dot(there, nearest);
            way = there;
          }
        }
      }
    }
    REQUIRE(best > -2.0f);
    return way;
  }

}  // namespace

TEST_CASE("a sky's light has the sky's color") {
  const Light red = LightsOf(Even({200, 60, 60}), Ground(), DOWN).course;
  const Light blue = LightsOf(Even({20, 40, 160}), Ground(), DOWN).course;
  for (const Vector3& front :
       {UP, DOWN, Vector3{.x = 1.0f}, Vector3{.z = -1.0f}}) {
    CHECK(On(red, front).red > 1.2f * On(red, front).blue);
    CHECK(On(blue, front).blue > 1.2f * On(blue, front).red);
  }
}

TEST_CASE("a level road stays as bright as it was under any sky") {
  const Picture sky =
      GENERATE(Even({200, 60, 60}), Even({0, 0, 0}), Even({255, 255, 255}),
               BrightAt(30, 100), BrightAt(200, 8));
  const Light light = LightsOf(sky, Ground(), DOWN).course;
  CHECK(BrightnessOf(On(light, UP)) == Approx(1.0f).margin(0.001));
  // What looks to a side or down gets less, but never next to nothing.
  CHECK(BrightnessOf(light.around) < 1.0f);
  CHECK(BrightnessOf(light.below) < BrightnessOf(light.around));
  CHECK(BrightnessOf(light.below) > 0.5f);
}

TEST_CASE("a sky that is as bright everywhere has no side it shines from") {
  const std::uint8_t grey =
      GENERATE(std::uint8_t{0}, std::uint8_t{90}, std::uint8_t{255});
  const Light light = LightsOf(Even({grey, grey, grey}), Ground(), DOWN).course;
  CHECK(light.color == Color{});
  // Nor has it a color of its own.
  CHECK(light.above.red == Approx(1.0f).margin(0.001));
  CHECK(light.above.blue == Approx(1.0f).margin(0.001));
}

TEST_CASE("the light comes from where the sky is brightest") {
  const Model sky = GameSky();
  const std::size_t row = GENERATE(110U, 150U, 200U);
  const std::size_t column = GENERATE(8U, 100U, 168U, 248U);
  CAPTURE(row, column);
  // The picture goes round the sky four times: of its four bright places it
  // is the one nearest to where the original's light comes from.
  const Vector3 original =
      GENERATE(Vector3{.x = -0.7f, .y = -0.7f}, Vector3{.y = -0.7f, .z = 0.7f});
  const Light light =
      LightsOf(BrightAt(row, column), Ground(), original).course;
  CHECK(BrightnessOf(light.color) > 0.2f);
  CHECK(Length(light.direction) == Approx(1.0f));
  const Vector3 bright = WhereSkyShows(
      sky, (static_cast<float>(row) + 0.5f) / SIZE,
      (static_cast<float>(column) + 0.5f) / SIZE, -1.0f * original);
  // Within the size of the places it looks at, some six degrees.
  CHECK(Dot(-1.0f * light.direction, bright) > 0.99f);
}

TEST_CASE("a light from the horizon comes from a little above it") {
  // Or it wouldn't reach the road at all.
  const Light light = LightsOf(BrightAt(30, 100), Ground(), DOWN).course;
  CHECK(light.direction.y < -0.15f);
  CHECK(light.direction.y > -0.3f);
}

TEST_CASE("the machines keep the original's grey light, in the sky's colors") {
  const SkyLights lights = LightsOf(BrightAt(150, 100), Ground(), DOWN);
  constexpr Light ORIGINAL;
  CHECK(BrightnessOf(lights.machines.above) ==
        Approx(BrightnessOf(ORIGINAL.above)));
  CHECK(BrightnessOf(lights.machines.color) ==
        Approx(BrightnessOf(ORIGINAL.color)));
  CHECK(lights.machines.direction == lights.course.direction);
  const Light red = LightsOf(Even({200, 60, 60}), Ground(), DOWN).machines;
  CHECK(red.above.red > 1.2f * red.above.blue);
  CHECK(red.color.red > 1.2f * red.color.blue);
}

TEST_CASE("the game's sunset is warm and its night is cold") {
  const auto pictures = ace::tests::GameFiles(".bmp");
  const auto lightsOf = [&](const std::string& number) {
    const auto read = [&](const std::string& name) {
      return ace::assets::ReadPicture(pictures.at(name + number + ".bmp"),
                                      name);
    };
    return LightsOf(read("sky"), read("ground"), DOWN);
  };
  const SkyLights sunset = lightsOf("1");
  const SkyLights night = lightsOf("2");
  const SkyLights evening = lightsOf("3");
  // How much more red than blue a level surface gets.
  const auto warmth = [](const Light& light) {
    const Color color = On(light, UP);
    return color.red / color.blue;
  };
  CHECK(warmth(sunset.course) > 1.15f);
  CHECK(warmth(night.course) < 0.92f);
  CHECK(warmth(evening.course) > 1.1f);
  // The same machine too.
  CHECK(warmth(sunset.machines) > 1.15f);
  CHECK(warmth(night.machines) < 1.0f);
  CHECK(warmth(evening.machines) > 1.1f);
}

TEST_CASE("any picture can shed light") {
  const Picture pixel{.width = 1, .height = 1, .pixels = {10, 20, 30, 255}};
  const Light light = LightsOf(pixel, pixel, DOWN).course;
  CHECK(BrightnessOf(On(light, UP)) == Approx(1.0f).margin(0.001));
}
