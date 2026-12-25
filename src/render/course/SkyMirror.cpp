#include "render/course/SkyMirror.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace ace::render {

  namespace {

    using assets::Picture;
    using math::Vector3;

    // Pixels along a side of the round picture: some two degrees each.
    constexpr std::size_t SIZE = 128;
    // Along a side of what each of the sky's pictures becomes for it, and how
    // many of the picture's pixels are read for each of those: clouds are soft.
    constexpr std::size_t FINEST = 64;
    constexpr std::size_t READ = 4;
    // The horizon has gone over into the ground this far below it, as the sine
    // of the angle.
    constexpr float GROUND_BEGINS = 0.25f;
    // How far into a tunnel there is still some of the sky.
    constexpr float LAST_SKY = 500.0f;

    Color MixOf(const Color& from, const Color& to, float part) {
      return {
          .red = std::lerp(from.red, to.red, part),
          .green = std::lerp(from.green, to.green, part),
          .blue = std::lerp(from.blue, to.blue, part),
      };
    }

    Color PixelOf(const Picture& picture, std::size_t x, std::size_t y) {
      const std::size_t at = (y * picture.width + x) * Picture::BYTES_PER_PIXEL;
      constexpr float WHOLE = 255.0f;
      return {
          .red = static_cast<float>(picture.pixels.at(at)) / WHOLE,
          .green = static_cast<float>(picture.pixels.at(at + 1)) / WHOLE,
          .blue = static_cast<float>(picture.pixels.at(at + 2)) / WHOLE,
      };
    }

    // As the graphics processor reads it: between the pixels, and repeated
    // past the edges.
    Color ColorAt(const Picture& picture, float u, float v) {
      const auto between = [](float place, std::size_t size) {
        const float at = place * static_cast<float>(size) - 0.5f;
        const float first = std::floor(at);
        const auto wrapped = [&](float pixel) {
          const auto sides = static_cast<float>(size);
          return static_cast<std::size_t>(pixel -
                                          std::floor(pixel / sides) * sides) %
                 size;
        };
        struct Between {
          std::size_t first;
          std::size_t second;
          float part;
        };
        return Between{
            .first = wrapped(first),
            .second = wrapped(first + 1.0f),
            .part = at - first,
        };
      };
      const auto across = between(u, picture.width);
      const auto down = between(v, picture.height);
      const auto inRow = [&](std::size_t y) {
        return MixOf(PixelOf(picture, across.first, y),
                     PixelOf(picture, across.second, y), across.part);
      };
      return MixOf(inRow(down.first), inRow(down.second), down.part);
    }

    // One of the sky's triangles, and the picture on it.
    struct Triangle {
      std::array<Vertex, 3> corners;
      const Picture* picture = nullptr;
    };

    // The place in a picture.
    struct Place {
      float u = 0.0f;
      float v = 0.0f;
    };

    // Where a line from the sky's middle meets a triangle, if it does.
    std::optional<Place> PlaceOn(const Triangle& triangle, const Vector3& way) {
      const auto& [a, b, c] = triangle.corners;
      const Vector3 along = b.position - a.position;
      const Vector3 other = c.position - a.position;
      const Vector3 square = Cross(way, other);
      const float volume = Dot(along, square);
      if (volume == 0.0f) {
        return std::nullopt;
      }
      // At a side two triangles have in common neither may miss it.
      constexpr float RIM = 1e-4f;
      const Vector3 from = -1.0f * a.position;
      const float second = Dot(from, square) / volume;
      const Vector3 turned = Cross(from, along);
      const float third = Dot(way, turned) / volume;
      if (second < -RIM || third < -RIM || second + third > 1.0f + RIM ||
          Dot(other, turned) / volume <= 0.0f) {
        return std::nullopt;
      }
      const float first = 1.0f - second - third;
      return Place{
          .u = first * a.u + second * b.u + third * c.u,
          .v = first * a.v + second * b.v + third * c.v,
      };
    }

    // Small enough that no pixel of the round picture misses one of these.
    Picture Smaller(const Picture& picture) {
      Picture small{
          .width = std::min(picture.width, FINEST),
          .height = std::min(picture.height, FINEST),
      };
      // Spread evenly over a pixel's part of the large one.
      const auto placeOf = [](std::size_t pixel, std::size_t part,
                              std::size_t size, std::size_t from) {
        return (2 * (pixel * READ + part) + 1) * from / (2 * size * READ);
      };
      small.pixels.reserve(small.width * small.height *
                           Picture::BYTES_PER_PIXEL);
      for (std::size_t y = 0; y < small.height; ++y) {
        for (std::size_t x = 0; x < small.width; ++x) {
          std::array<std::size_t, Picture::BYTES_PER_PIXEL> sums{};
          for (std::size_t i = 0; i < READ * READ; ++i) {
            const std::size_t at =
                (placeOf(y, i / READ, small.height, picture.height) *
                     picture.width +
                 placeOf(x, i % READ, small.width, picture.width)) *
                sums.size();
            for (std::size_t part = 0; part < sums.size(); ++part) {
              sums.at(part) += picture.pixels.at(at + part);
            }
          }
          for (const std::size_t sum : sums) {
            small.pixels.push_back(
                static_cast<std::uint8_t>(sum / (READ * READ)));
          }
        }
      }
      return small;
    }

    using Colors = std::vector<Color>;

    // Each pixel with a quarter of those on both sides, across and down.
    Colors Softer(const Colors& colors) {
      const auto pass = [](const Colors& from, std::size_t step) {
        Colors to(from.size());
        for (std::size_t i = 0; i < from.size(); ++i) {
          const std::size_t at = i / step % SIZE;
          const Color& before = from.at(at == 0 ? i : i - step);
          const Color& after = from.at(at + 1 == SIZE ? i : i + step);
          to.at(i) = MixOf(from.at(i), MixOf(before, after, 0.5f), 0.5f);
        }
        return to;
      };
      return pass(pass(colors, 1), SIZE);
    }

    // Counted against the brightest, and what is darker darker still: the
    // lights of a real sky are far brighter than the rest of it, which a
    // picture can't show.
    Colors WithContrast(const Colors& colors) {
      const auto valueOf = [](const Color& color) {
        return std::max({color.red, color.green, color.blue});
      };
      // Not less than a picture's darkest that isn't black.
      float brightest = 1.0f / 255.0f;
      for (const Color& color : colors) {
        brightest = std::max(brightest, valueOf(color));
      }
      Colors changed;
      changed.reserve(colors.size());
      for (const Color& color : colors) {
        const float times = valueOf(color) / (brightest * brightest);
        changed.push_back({
            .red = times * color.red,
            .green = times * color.green,
            .blue = times * color.blue,
        });
      }
      return changed;
    }

    // How far a place is inside of a tunnel's mouth, from 0 to 1.
    float Inside(const Vector3& position, const Vector3& mouth,
                 const Vector3& inwards) {
      const Vector3 way = position - mouth;
      // Beyond that a tunnel can have turned round.
      if (Length(way) > 2.0f * LAST_SKY || Length(inwards) == 0.0f) {
        return 1.0f;
      }
      return std::clamp(Dot(way, Normalized(inwards)) / LAST_SKY, 0.0f, 1.0f);
    }

  }  // namespace

  float SkyOver(const game::Course& course, int segment,
                const Vector3& position) {
    // A course is a ring, whose last segment is the first one again.
    const auto count = static_cast<int>(course.segments.size()) - 1;
    const auto at = [&](int number) -> const game::CourseSegment& {
      return course.segments.at(
          static_cast<std::size_t>((number + count) % count));
    };
    const auto isTunnel = [&](int number) {
      return at(number).kind == game::RoadKind::TUNNEL;
    };
    if (!isTunnel(segment)) {
      return 1.0f;
    }
    int before = segment - 1;
    int after = segment + 1;
    while (isTunnel(before) && segment - before < count) {
      --before;
    }
    while (isTunnel(after) && after - segment < count) {
      ++after;
    }
    if (isTunnel(before)) {
      return 0.0f;
    }
    const Vector3& begin = at(before + 1).start;
    const Vector3& end = at(after).start;
    const float inside =
        std::min(Inside(position, begin, at(before + 1).control - begin),
                 Inside(position, end, at(after - 1).control - end));
    return 1.0f - inside * inside * (3.0f - 2.0f * inside);
  }

  Picture MirroredSky(std::span<const SkyPart> sky, const Vector3& scale,
                      const Color& horizon, const Color& ground) {
    std::vector<Picture> pictures;
    pictures.reserve(sky.size());
    std::vector<Triangle> triangles;
    for (const SkyPart& part : sky) {
      pictures.push_back(Smaller(*part.picture));
      for (auto rest = part.corners; rest.size() >= 3; rest = rest.subspan(3)) {
        Triangle& triangle = triangles.emplace_back();
        std::ranges::copy(rest.first(3), triangle.corners.begin());
        triangle.picture = &pictures.back();
      }
    }
    const auto colorOf = [&](const Vector3& way) {
      if (way.y < 0.0f) {
        return MixOf(horizon, ground, std::min(-way.y / GROUND_BEGINS, 1.0f));
      }
      // The same line, for a sky of the model's own size.
      const Vector3 inModel{
          .x = way.x / scale.x,
          .y = way.y / scale.y,
          .z = way.z / scale.z,
      };
      const Vector3 line = Normalized(inModel);
      for (const Triangle& triangle : triangles) {
        if (const auto place = PlaceOn(triangle, line)) {
          return ColorAt(*triangle.picture, place->u, place->v);
        }
      }
      return horizon;
    };
    Colors colors;
    colors.reserve(SIZE * SIZE);
    for (std::size_t row = 0; row < SIZE; ++row) {
      for (std::size_t column = 0; column < SIZE; ++column) {
        const auto from = [](std::size_t pixel) {
          return (static_cast<float>(pixel) + 0.5f) / (0.5f * SIZE) - 1.0f;
        };
        // The sine of half the angle from straight above.
        const float x = from(column);
        const float z = from(row);
        const float square = std::min(x * x + z * z, 1.0f);
        const float wide = 2.0f * std::sqrt(1.0f - square);
        colors.push_back(
            colorOf({.x = wide * x, .y = 1.0f - 2.0f * square, .z = wide * z}));
      }
    }
    colors = WithContrast(Softer(colors));
    Picture round{.width = SIZE, .height = SIZE};
    round.pixels.reserve(SIZE * SIZE * Picture::BYTES_PER_PIXEL);
    for (const auto& [red, green, blue] : colors) {
      for (const float value : {red, green, blue, 1.0f}) {
        round.pixels.push_back(static_cast<std::uint8_t>(
            std::lround(255.0f * std::clamp(value, 0.0f, 1.0f))));
      }
    }
    return round;
  }

}  // namespace ace::render
