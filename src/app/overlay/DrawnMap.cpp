#include "app/overlay/DrawnMap.hpp"

#include "app/display/Strokes.hpp"
#include "app/overlay/Overlay.hpp"
#include "assets/formats/Picture.hpp"
#include "render/text/Rim.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace ace::app {

  namespace {

    using assets::Picture;
    using render::Color;
    using render::RIM;
    using render::RIM_COVERS;

    // Half as wide as they are, in the original's units. The start line is as
    // wide as the road's.
    constexpr float ROAD = 1.2f;
    constexpr float PLAYER = 4.0f;
    constexpr float OTHER = 2.6f;
    // How far the start line goes to each side of the road's middle.
    constexpr float START_LENGTH = 4.0f;
    // Also where the road runs along the map's edge.
    static_assert(START_LENGTH + ROAD + RIM <= CourseMap::EDGE * RaceMap::SIDE);

    constexpr Color OTHER_COLOR{.red = 0.1f, .green = 0.45f, .blue = 1.0f};

    // How far each pixel of a square picture is from the nearest of the
    // lines drawn into it, as far as that matters.
    class Distances {
    public:
      // reach: farther away is as good as anywhere.
      Distances(std::size_t side, float reach)
          : side(side),
            reach(reach),
            nearest(side * side, std::numeric_limits<float>::max()) {}

      // In pixels.
      void Draw(const Stroke& stroke) {
        const auto [left, right] = std::minmax(stroke.from.x, stroke.to.x);
        const auto [top, bottom] = std::minmax(stroke.from.y, stroke.to.y);
        for (std::size_t y = First(top); y < End(bottom); ++y) {
          for (std::size_t x = First(left); x < End(right); ++x) {
            const Point middle{
                .x = static_cast<float>(x) + 0.5f,
                .y = static_cast<float>(y) + 0.5f,
            };
            float& distance = nearest.at(y * side + x);
            distance = std::min(distance, DistanceTo(stroke, middle));
          }
        }
      }

      [[nodiscard]] float At(std::size_t pixel) const {
        return nearest.at(pixel);
      }

    private:
      [[nodiscard]] std::size_t Within(float place) const {
        return static_cast<std::size_t>(
            std::clamp(place, 0.0f, static_cast<float>(side)));
      }

      [[nodiscard]] std::size_t First(float edge) const {
        return Within(std::floor(edge - reach));
      }

      [[nodiscard]] std::size_t End(float edge) const {
        return Within(std::ceil(edge + reach));
      }

      std::size_t side;
      float reach;
      std::vector<float> nearest;
    };

    // White lines this wide on both sides of their middle, with a dark edge
    // that lets a little through.
    Picture WhiteWithRim(std::size_t side, const Distances& distances,
                         float half, float rim) {
      Picture picture{.width = side, .height = side, .pixels = {}};
      picture.pixels.reserve(side * side * Picture::BYTES_PER_PIXEL);
      const auto byte = [](float part) {
        return static_cast<std::uint8_t>(std::lround(part * 255.0f));
      };
      for (std::size_t pixel = 0; pixel < side * side; ++pixel) {
        const float distance = distances.At(pixel);
        const float white = CoverAt(distance - half);
        const float dark = RIM_COVERS * CoverAt(distance - half - rim);
        const std::uint8_t color = byte(white);
        picture.pixels.insert(
            picture.pixels.end(),
            {color, color, color, byte(white + dark * (1.0f - white))});
      }
      return picture;
    }

    // The line across the road at its start; none on a road that goes
    // nowhere.
    std::optional<Stroke> StartLine(const std::vector<Point>& road,
                                    float half) {
      const auto next = std::ranges::find_if(
          road, [&](const Point& point) { return point != road.front(); });
      if (next == road.end()) {
        return std::nullopt;
      }
      const Point& start = road.front();
      const Point way{.x = next->x - start.x, .y = next->y - start.y};
      const float part = half / std::hypot(way.x, way.y);
      const Point side{.x = -way.y * part, .y = way.x * part};
      return Stroke{
          .from = {.x = start.x - side.x, .y = start.y - side.y},
          .to = {.x = start.x + side.x, .y = start.y + side.y},
      };
    }

    // unit: how many pixels one of the original's is.
    Picture DrawRoad(const CourseMap& map, std::size_t side, float unit) {
      const auto pixels = static_cast<float>(side);
      const auto draw = [&](Distances& distances, const Stroke& stroke) {
        const auto scaled = [&](const Point& point) {
          return Point{.x = point.x * pixels, .y = point.y * pixels};
        };
        distances.Draw({.from = scaled(stroke.from), .to = scaled(stroke.to)});
      };
      Distances distances(side, (ROAD + RIM) * unit + 1.0f);
      const std::vector<Point>& road = map.Road();
      for (std::size_t i = 1; i < road.size(); ++i) {
        draw(distances, {.from = road.at(i - 1), .to = road.at(i)});
      }
      if (const auto start = StartLine(road, START_LENGTH / RaceMap::SIDE)) {
        draw(distances, *start);
      }
      return WhiteWithRim(side, distances, ROAD * unit, RIM * unit);
    }

    // With an empty pixel around it, so that it can stand between the
    // screen's own ones and still has a smooth edge.
    Picture DrawDot(float half, float unit) {
      const auto side =
          2 * static_cast<std::size_t>(std::ceil((half + RIM) * unit)) + 2;
      Distances distances(side, static_cast<float>(side));
      const float middle = static_cast<float>(side) / 2.0f;
      const Point point{.x = middle, .y = middle};
      distances.Draw({.from = point, .to = point});
      return WhiteWithRim(side, distances, half * unit, RIM * unit);
    }

  }  // namespace

  DrawnMap::DrawnMap(const render::Gpu& gpu, const game::Course& course)
      : gpu(&gpu), map(course) {}

  const CourseMap& DrawnMap::Map() const {
    return map;
  }

  void DrawnMap::SetScale(const render::PixelScale& next) {
    if (pictures && next == scale) {
      return;
    }
    scale = next;
    const float unit = scale.down;
    const auto side = static_cast<std::size_t>(
        std::max(std::lround(RaceMap::SIDE * unit), 1L));
    pictures.emplace(Pictures{
        .road = {*gpu, DrawRoad(map, side, unit)},
        .player = {*gpu, DrawDot(PLAYER, unit)},
        .other = {*gpu, DrawDot(OTHER, unit)},
    });
  }

  void DrawnMap::Add(std::vector<render::FlatItem>& flats, const RaceMap& shown,
                     const PictureFrame& frame) const {
    if (!pictures) {
      return;
    }
    // In the screen's pixels: a texture as large as it is, from there on.
    const auto add = [&](const render::Texture& texture, float left, float top,
                         const Color& tint) {
      flats.push_back({
          .texture = &texture,
          .from = {.right = texture.Width(), .bottom = texture.Height()},
          .to =
              {
                  .left = left / scale.across,
                  .top = top / scale.down,
                  .right = (left + texture.Width()) / scale.across,
                  .bottom = (top + texture.Height()) / scale.down,
              },
          .tint = tint,
      });
    };
    const float left =
        std::round((shown.place.left + frame.margin) * scale.across);
    const float top = std::round(shown.place.top * scale.down);
    add(pictures->road, left, top, render::WHITE);
    const auto addDot = [&](const render::Texture& dot, const Point& place,
                            const Color& tint) {
      add(dot, left + place.x * pictures->road.Width() - dot.Width() / 2.0f,
          top + place.y * pictures->road.Height() - dot.Height() / 2.0f, tint);
    };
    // The player's last, over the others.
    for (std::size_t car = shown.machines.size() - 1; car > 0; --car) {
      addDot(pictures->other, shown.machines.at(car), OTHER_COLOR);
    }
    addDot(pictures->player, shown.machines.front(), NUMBERS_COLOR);
  }

}  // namespace ace::app
