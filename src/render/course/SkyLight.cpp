#include "render/course/SkyLight.hpp"

#include "render/course/Horizon.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace ace::render {

  namespace {

    using assets::Picture;
    using math::Vector3;

    // How much of all this there is: 0 is the original's look (picked from
    // pictures of a race in several strengths).
    constexpr float STRENGTH = 0.65f;
    // Grey light that is always there: without it a black sky would leave the
    // course black, and a dark one would color it like a lamp.
    constexpr float ALWAYS = 0.15f;
    // How bright the light is that shines one way, against all the other on a
    // level road, under a sky that is black but for one white place.
    constexpr float ONE_WAY = 0.8f;
    // The ground throws back as much as if it were half this grey. The
    // original's textures are painted for full light, so what looks to a side
    // or down must not get too dark.
    constexpr float THROWN_BACK = 0.85f;

    constexpr float DEGREE = std::numbers::pi_v<float> / 180.0f;
    // Light from lower than this wouldn't reach the road.
    constexpr float LOWEST = 12.0f * DEGREE;

    // Where a sky's picture is on the sky, whose shape is the same for all
    // three. It goes round it four times, against the sun, and begins this
    // far round from z to x.
    constexpr float BEGIN = 154.0f * DEGREE;
    constexpr int TIMES = 4;
    constexpr float QUARTER = 0.5f * std::numbers::pi_v<float>;

    // How high over the horizon a part of its height is. The sky's walls have
    // corners there; above the last lies the lid.
    struct WallCorner {
      float part = 0.0f;
      float angle = 0.0f;
    };
    constexpr std::array<WallCorner, 4> WALL{
        {
            {.part = 0.0f, .angle = 0.0f},
            {.part = 0.522f, .angle = 17.3f * DEGREE},
            {.part = 0.612f, .angle = 21.1f * DEGREE},
            {.part = 0.992f, .angle = 45.4f * DEGREE},
        },
    };

    float AngleAt(float part) {
      for (std::size_t i = 1; i < WALL.size(); ++i) {
        const auto& [end, last] = WALL.at(i);
        if (part <= end) {
          const auto& [begin, first] = WALL.at(i - 1);
          return std::lerp(first, last, (part - begin) / (end - begin));
        }
      }
      return WALL.back().angle;
    }

    Color operator+(const Color& a, const Color& b) {
      return {
          .red = a.red + b.red,
          .green = a.green + b.green,
          .blue = a.blue + b.blue,
      };
    }

    Color operator*(float times, const Color& color) {
      return {
          .red = times * color.red,
          .green = times * color.green,
          .blue = times * color.blue,
      };
    }

    // What a surface of one color throws back of a light.
    Color ThrownBack(const Color& surface, const Color& light) {
      return {
          .red = surface.red * light.red,
          .green = surface.green * light.green,
          .blue = surface.blue * light.blue,
      };
    }

    float BrightnessOf(const Color& color) {
      return GreyOf(color).red;
    }

    // The same color, as bright as white. It must not be black.
    Color HueOf(const Color& color) {
      return 1.0f / BrightnessOf(color) * color;
    }

    // Of a light only so much, and for the rest white.
    Color Weakened(const Color& light) {
      return (1.0f - STRENGTH) * WHITE + STRENGTH * light;
    }

    constexpr Color ALWAYS_THERE{
        .red = ALWAYS,
        .green = ALWAYS,
        .blue = ALWAYS,
    };

    // What the sky sheds from all its places together.
    struct Shed {
      // On what looks straight up.
      Color down;
      // On what looks to a side, but only from the half that is sky.
      Color sideways;
    };

    Shed ShedBy(const Picture& sky) {
      constexpr int BANDS = 64;
      // How much a surface gets of the sky up to an angle: a level one of what
      // is high, an upright one of what is low.
      const auto forLevel = [](float angle) {
        return std::sin(angle) * std::sin(angle);
      };
      const auto forUpright = [](float angle) {
        return (angle + std::sin(angle) * std::cos(angle)) / QUARTER;
      };
      Shed shed;
      const auto add = [&](const Color& color, float from, float to) {
        shed.down = shed.down + (forLevel(to) - forLevel(from)) * color;
        shed.sideways =
            shed.sideways + (forUpright(to) - forUpright(from)) * color;
      };
      // The game's pictures are black below this, where the haze is.
      constexpr int FIRST = 3;
      add(HorizonOf(sky), 0.0f, AngleAt(static_cast<float>(FIRST) / BANDS));
      for (int band = FIRST; band < BANDS; ++band) {
        const float from = static_cast<float>(band) / BANDS;
        const float to = static_cast<float>(band + 1) / BANDS;
        add(ColorOfRows(sky, from, to), AngleAt(from), AngleAt(to));
      }
      // Where the last row is black, there is still some color below it.
      const Color last = ColorOfRows(sky, 1.0f, 1.0f);
      const Color clouds = CloudsOf(sky);
      add(BrightnessOf(clouds) > BrightnessOf(last) ? clouds : last,
          AngleAt(1.0f), QUARTER);
      return shed;
    }

    // How bright the squares are that a sky's picture is divided into.
    constexpr std::size_t SQUARES = 16;
    using Squares = std::array<std::array<float, SQUARES>, SQUARES>;

    Squares SquaresOf(const Picture& sky) {
      // A picture can be smaller than that: then some squares show the same.
      const auto begin = [](std::size_t square, std::size_t size) {
        return std::min(square * size / SQUARES, size - 1);
      };
      const auto end = [&](std::size_t square, std::size_t size) {
        return std::max((square + 1) * size / SQUARES, begin(square, size) + 1);
      };
      Squares squares{};
      for (std::size_t row = 0; row < SQUARES; ++row) {
        for (std::size_t column = 0; column < SQUARES; ++column) {
          float sum = 0.0f;
          float pixels = 0.0f;
          for (std::size_t y = begin(row, sky.height); y < end(row, sky.height);
               ++y) {
            for (std::size_t x = begin(column, sky.width);
                 x < end(column, sky.width); ++x) {
              const std::size_t at =
                  (y * sky.width + x) * Picture::BYTES_PER_PIXEL;
              sum += BrightnessOf({
                  .red = static_cast<float>(sky.pixels.at(at)),
                  .green = static_cast<float>(sky.pixels.at(at + 1)),
                  .blue = static_cast<float>(sky.pixels.at(at + 2)),
              });
              pixels += 1.0f;
            }
          }
          squares.at(row).at(column) = sum / (255.0f * pixels);
        }
      }
      return squares;
    }

    // The brightest place of a sky.
    struct Brightest {
      // Parts of the picture's width and height.
      float across = 0.0f;
      float up = 0.0f;
      // From 0, where all is as bright, to almost 1: white in a black sky.
      float contrast = 0.0f;
    };

    Brightest BrightestOf(const Picture& sky) {
      const Squares squares = SquaresOf(sky);
      Brightest found;
      float most = -1.0f;
      float brightest = 0.0f;
      float darkest = 1.0f;
      // Not the black edge at the horizon, and not the lid.
      for (std::size_t row = 1; row + 1 < SQUARES; ++row) {
        for (std::size_t column = 0; column < SQUARES; ++column) {
          const auto& beside = squares.at(row);
          const float here = beside.at(column);
          brightest = std::max(brightest, here);
          darkest = std::min(darkest, here);
          // With those beside it, as the picture goes on at its edges.
          const float together =
              0.5f * here + 0.25f * beside.at((column + 1) % SQUARES) +
              0.25f * beside.at((column + SQUARES - 1) % SQUARES);
          if (together > most) {
            most = together;
            found.across = (static_cast<float>(column) + 0.5f) / SQUARES;
            found.up = (static_cast<float>(row) + 0.5f) / SQUARES;
          }
        }
      }
      found.contrast = (brightest - darkest) / (brightest + ALWAYS);
      return found;
    }

    // The way light shines from there: of the sky's four such places, from
    // the one nearest to where the original's light comes from.
    Vector3 WayFrom(const Brightest& place, const Vector3& original) {
      const float angle = std::max(AngleAt(place.up), LOWEST);
      Vector3 best;
      float nearest = -2.0f;
      for (int time = 0; time < TIMES; ++time) {
        const float around =
            BEGIN - QUARTER * (static_cast<float>(time) + place.across);
        const Vector3 way{
            .x = -std::cos(angle) * std::sin(around),
            .y = -std::sin(angle),
            .z = -std::cos(angle) * std::cos(around),
        };
        if (const float near = Dot(way, original); near > nearest) {
          nearest = near;
          best = way;
        }
      }
      return best;
    }

  }  // namespace

  SkyLights LightsOf(const Picture& sky, const Picture& ground,
                     const Vector3& original) {
    const Brightest place = BrightestOf(sky);
    const Vector3 direction = WayFrom(place, original);
    const auto [down, sideways] = ShedBy(sky);
    const float unscaled = BrightnessOf(down + ALWAYS_THERE);
    // Its color is the horizon's, as the haze's is: the brightest clouds are
    // almost white even at sunset.
    const Color hue = HueOf(HorizonOf(sky) + ALWAYS_THERE);
    const Color oneWay = ONE_WAY * place.contrast * unscaled * hue;

    // A level road gets as much as it had without all this.
    const Color level = down + ALWAYS_THERE + -direction.y * oneWay;
    const float scale = 1.0f / BrightnessOf(level);
    const Color above = scale * (down + ALWAYS_THERE);
    const Color below = ThrownBack(
        0.5f * ColorOfRows(ground, 0.0f, 1.0f) + 0.5f * THROWN_BACK * WHITE,
        scale * level);
    // Half of what an upright wall sees is the ground.
    const Color around =
        0.5f * scale * (sideways + ALWAYS_THERE) + 0.5f * below;

    const float half = GREY.red;
    const float brightness = BrightnessOf(above);
    const auto forMachines = [&](const Color& light) {
      return half * Weakened(1.0f / brightness * light);
    };
    return {
        .course =
            {
                .above = Weakened(above),
                .around = Weakened(around),
                .below = Weakened(below),
                .color = STRENGTH * scale * oneWay,
                .direction = direction,
            },
        .machines =
            {
                .above = forMachines(above),
                .around = forMachines(around),
                .below = forMachines(below),
                .color = half * Weakened(hue),
                .direction = direction,
            },
    };
  }

}  // namespace ace::render
