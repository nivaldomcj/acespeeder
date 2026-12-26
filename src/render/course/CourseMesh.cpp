#include "render/course/CourseMesh.hpp"

#include "game/course/Road.hpp"
#include "render/course/CurveParts.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace ace::render {

  namespace {

    using game::Course;
    using game::CourseSegment;
    using game::PlaceOnRoad;
    using game::ROAD_MIDDLE;
    using game::RoadKind;
    using math::Orientation;
    using math::Vector3;

    // A rectangle of the road's texture: u across the road, from its edge
    // inwards, and v along it.
    struct TextureCell {
      float u0 = 0.0f;
      float v0 = 0.0f;
      float u1 = 0.0f;
      float v1 = 0.0f;
    };

    // The texture's upper half is eight small cells, its lower one two
    // large ones. Each is used up to just inside its edges, so that none
    // shows its neighbour.
    TextureCell CellOf(float column, float row, float size) {
      constexpr float INSIDE = 0.0025f;
      return {
          .u0 = column * size + INSIDE,
          .v0 = row * size + INSIDE,
          .u1 = (column + 1.0f) * size - INSIDE,
          .v1 = (row + 1.0f) * size - INSIDE,
      };
    }

    // The cell for a lane with this surface, which counts from 1.
    TextureCell SurfaceCell(int surface, std::size_t lane) {
      constexpr int FIRST_FLOOR = 9;
      // One of the walls runs the other way on the road's right side.
      constexpr int ARROWS = 7;
      if (surface >= FIRST_FLOOR) {
        return CellOf(static_cast<float>(surface - FIRST_FLOOR), 1.0f, 0.5f);
      }
      const int index = surface - 1;
      const int row = index / 4;
      TextureCell cell =
          CellOf(static_cast<float>(index % 4), static_cast<float>(row), 0.25f);
      constexpr std::size_t FLOOR = 3;
      if (lane > FLOOR) {
        std::swap(cell.u0, cell.u1);
        if (surface == ARROWS) {
          std::swap(cell.v0, cell.v1);
        }
      }
      return cell;
    }

    // A place on the road for the faces that close an open end: across the
    // road, and below it.
    struct EndCorner {
      float across = 0.0f;
      float height = 0.0f;
    };
    using EndTriangle = std::array<EndCorner, 3>;

    // The road's bottom, 200 under it, which only its open ends show.
    constexpr EndCorner BOTTOM_LEFT{.across = 3.2f, .height = -200.0f};
    constexpr EndCorner BOTTOM_RIGHT{.across = 3.8f, .height = -200.0f};

    // On the road itself.
    constexpr EndCorner On(float across) {
      return {.across = across};
    }

    constexpr std::array<EndTriangle, 6> TROUGH_END{
        {
            {{On(1.0f), On(2.0f), On(3.0f)}},
            {{On(1.0f), On(3.0f), BOTTOM_LEFT}},
            {{BOTTOM_LEFT, On(3.0f), On(4.0f)}},
            {{BOTTOM_LEFT, On(4.0f), BOTTOM_RIGHT}},
            {{BOTTOM_RIGHT, On(4.0f), On(6.0f)}},
            {{On(4.0f), On(5.0f), On(6.0f)}},
        },
    };
    constexpr std::array<EndTriangle, 2> SLAB_END{
        {
            {{On(3.0f), On(4.0f), On(2.0f)}},
            {{On(4.0f), On(5.0f), On(2.0f)}},
        },
    };
    // Two rails.
    constexpr std::array<EndTriangle, 2> RAILS_END{
        {
            {{On(2.0f), On(3.0f), On(1.0f)}},
            {{On(4.0f), On(5.0f), On(6.0f)}},
        },
    };

    // A tunnel's end is a funnel instead.
    std::span<const EndTriangle> EndOf(RoadKind kind) {
      switch (kind) {
        case RoadKind::LOW_WALLS:
        case RoadKind::KERBS:
        case RoadKind::HIGH_WALLS:
          return TROUGH_END;
        case RoadKind::SLAB:
          return SLAB_END;
        case RoadKind::RAILS:
          return RAILS_END;
        case RoadKind::TUNNEL:
        case RoadKind::GAP:
          return {};
      }
    }

    // An end is drawn a little before the next segment starts, so that the
    // road still has this segment's outline there.
    constexpr float ALMOST_ONE = 0.9999f;

    class RoadBuilder {
    public:
      RoadBuilder(const Course& course, std::span<const TintedStretch> tinted,
                  float farthest)
          : course(&course),
            tinted(tinted),
            farthest(farthest),
            lightUp(CourseLight(course).up) {}

      RoadPiece Build(std::size_t index) {
        const CourseSegment& segment = course->segments.at(index);
        piece = {};
        if (segment.startsDifferent) {
          AddEnd(index, 0.0f);
        }
        const std::vector<int> parts = PartsOf(index);
        for (std::size_t lane = 0; lane + 1 < game::CrossSection::CORNERS;
             ++lane) {
          if (segment.surfaces.at(lane) != 0) {
            AddLane(index, lane, parts);
          }
        }
        if (segment.endsDifferent) {
          AddEnd(index, ALMOST_ONE);
        }
        return std::move(piece);
      }

    private:
      [[nodiscard]] Vector3 At(std::size_t index, float along, float across,
                               float height) const {
        game::RoadPlace place = PlaceOnRoad(0.0f, across, height);
        place.segment = static_cast<int>(index);
        place.along = along;
        return PositionInWorld(*course, place);
      }

      // Which way the road runs and leans.
      [[nodiscard]] Orientation RoadAt(std::size_t index, float along) const {
        game::RoadPlace place = PlaceOnRoad(0.0f, ROAD_MIDDLE, 0.0f);
        place.segment = static_cast<int>(index);
        place.along = along;
        return RoadOrientation(*course, place);
      }

      // Out of a lane, on the side that shows: square to the way the road
      // runs and to the lane's own slope. The road runs on without a bend
      // from one segment to the next, and so does this.
      [[nodiscard]] Vector3 FrontOf(std::size_t index, float along,
                                    float lane) const {
        const Vector3 across =
            At(index, along, lane + 1.0f, 0.0f) - At(index, along, lane, 0.0f);
        const Vector3 front = Cross(RoadAt(index, along).forward, across);
        const float length = Length(front);
        // A lane without any width shows nothing.
        return length > 0.0f ? 1.0f / length * front : Vector3{.y = 1.0f};
      }

      // The color of the road at a place: 1 where it leans 45 degrees to the
      // left, as seen at the start, 0.8 where it faces the other way, and
      // tinted where a stretch says so. The tint is the one half a row after
      // begin, where the row or the open end it colors starts.
      [[nodiscard]] Color ColorAt(std::size_t index, float begin, float along,
                                  float brightness) const {
        constexpr float MOST_TINT = 0.2f;
        const float shade = 0.9f + 0.1f * Dot(RoadAt(index, along).up, lightUp);
        Color color{.red = shade, .green = shade, .blue = shade};

        const float halfRow =
            0.5f / static_cast<float>(course->segments.at(index).length);
        const float position = static_cast<float>(index) + begin + halfRow;
        const auto stretch =
            std::ranges::find_if(tinted, [&](const TintedStretch& candidate) {
              return candidate.begin < position && position < candidate.end;
            });
        if (stretch != tinted.end()) {
          const float part =
              (position - stretch->begin) / (stretch->end - stretch->begin);
          const float tint = MOST_TINT * (1.0f - std::abs(2.0f * part - 1.0f));
          color.red += tint * stretch->change.x;
          color.green += tint * stretch->change.y;
          color.blue += tint * stretch->change.z;
        }
        return {
            .red = brightness * color.red,
            .green = brightness * color.green,
            .blue = brightness * color.blue,
        };
      }

      // Into how many parts each row of a segment is divided. All lanes are
      // divided as the floor needs it, or there would be gaps between them.
      [[nodiscard]] std::vector<int> PartsOf(std::size_t index) const {
        const int rows = course->segments.at(index).length;
        std::vector<int> parts;
        parts.reserve(static_cast<std::size_t>(rows));
        for (int row = 0; row < rows; ++row) {
          parts.push_back(PartsWithin(farthest, [&](float along, float across) {
            return At(
                index,
                (static_cast<float>(row) + along) / static_cast<float>(rows),
                static_cast<float>(game::ROAD_LANE) + across, 0.0f);
          }));
        }
        return parts;
      }

      // One strip of the road, between two corners of its outline: as many
      // rows as the segment is long, each of two triangles for each of its
      // parts.
      void AddLane(std::size_t index, std::size_t lane,
                   const std::vector<int>& parts) {
        const CourseSegment& segment = course->segments.at(index);
        const TextureCell cell = SurfaceCell(segment.surfaces.at(lane), lane);
        const auto left = static_cast<float>(lane);
        const auto rows = static_cast<float>(segment.length);
        for (int row = 0; row < segment.length; ++row) {
          const auto number = static_cast<float>(row);
          const Color color =
              ColorAt(index, number / rows, (number + 0.5f) / rows, 1.0f);
          const int count = parts.at(static_cast<std::size_t>(row));
          for (int part = 0; part < count; ++part) {
            const auto line = [&](int which) {
              // How far through the row.
              const float in =
                  static_cast<float>(which) / static_cast<float>(count);
              const float along = (number + in) / rows;
              const Vector3 front = FrontOf(index, along, left);
              return std::pair{
                  Vertex{
                      .position = At(index, along, left, 0.0f),
                      .normal = front,
                      .u = cell.u0,
                      .v = in * cell.v1 + (1.0f - in) * cell.v0,
                      .color = color,
                  },
                  Vertex{
                      .position = At(index, along, left + 1.0f, 0.0f),
                      .normal = front,
                      .u = cell.u1,
                      .v = in * cell.v1 + (1.0f - in) * cell.v0,
                      .color = color,
                  },
              };
            };
            const auto [nearLeft, nearRight] = line(part);
            const auto [farLeft, farRight] = line(part + 1);
            piece.textured.insert(piece.textured.end(), {
                                                            nearLeft,
                                                            farLeft,
                                                            nearRight,  //
                                                            farRight,
                                                            nearRight,
                                                            farLeft,
                                                        });
          }
        }
      }

      void AddEnd(std::size_t index, float along) {
        constexpr float DARK = 0.4f;
        const RoadKind kind = course->segments.at(index).kind;
        if (kind == RoadKind::TUNNEL) {
          AddFunnel(index, along);
          return;
        }
        const Color color = ColorAt(index, along, along, DARK);
        const Vector3 forward = RoadAt(index, along).forward;
        const Vector3 front = along == 0.0f ? -1.0f * forward : forward;
        for (const EndTriangle& triangle : EndOf(kind)) {
          for (std::size_t i = 0; i < triangle.size(); ++i) {
            // The far end shows its other side.
            const EndCorner& corner =
                triangle.at(along == 0.0f ? i : triangle.size() - 1 - i);
            piece.plain.push_back({
                .position = At(index, along, corner.across, corner.height),
                .normal = front,
                .color = color,
            });
          }
        }
      }

      // The mouth of a tunnel: four walls that widen outwards.
      void AddFunnel(std::size_t index, float along) {
        constexpr float WIDER = 500.0f / std::numbers::sqrt2_v<float>;
        constexpr float HIGHER = 300.0f / std::numbers::sqrt2_v<float>;
        constexpr float DEEP = 300.0f;
        // Around the opening, from its bottom left corner.
        constexpr std::array<float, 4> CORNERS{3.0f, 4.0f, 5.0f, 6.0f};

        const bool atStart = along == 0.0f;
        const TextureCell cell = CellOf(3.0f, 1.0f, 0.25f);
        const Color color = ColorAt(index, along, along, 1.0f);
        const Orientation road = RoadAt(index, along);

        const auto inner = [&](std::size_t i) {
          return At(index, along, CORNERS.at(i), 0.0f);
        };
        const auto outer = [&](std::size_t i) {
          const bool right = i == 1 || i == 2;
          const bool top = i >= 2;
          return inner(i) + ToWorld(
                                {
                                    .x = right ? WIDER : -WIDER,
                                    .y = top ? HIGHER : -HIGHER,
                                    .z = atStart ? DEEP : -DEEP,
                                },
                                road);
        };
        for (std::size_t i = 0; i < CORNERS.size(); ++i) {
          const std::size_t next = (i + 1) % CORNERS.size();
          const std::array<Vector3, 4> wall =
              atStart
                  ? std::array{inner(i), inner(next), outer(next), outer(i)}
                  : std::array{outer(i), outer(next), inner(next), inner(i)};
          // From its diagonals.
          const Vector3 front = Normalized(
              Cross(wall.at(2) - wall.at(0), wall.at(3) - wall.at(1)));
          const auto corner = [&](std::size_t at) {
            return Vertex{
                .position = wall.at(at),
                .normal = front,
                .u = at == 1 || at == 2 ? cell.u1 : cell.u0,
                .v = at >= 2 ? cell.v1 : cell.v0,
                .color = color,
            };
          };
          piece.textured.insert(piece.textured.end(), {
                                                          corner(0),
                                                          corner(1),
                                                          corner(2),  //
                                                          corner(0),
                                                          corner(2),
                                                          corner(3),
                                                      });
        }
      }

      const Course* course;
      std::span<const TintedStretch> tinted;
      float farthest;
      Vector3 lightUp;
      RoadPiece piece;
    };

  }  // namespace

  math::Orientation CourseLight(const game::Course& course) {
    return math::Facing({.x = 1.0f, .y = 1.0f}, {}) *
           RoadOrientation(course, PlaceOnRoad(0.0f, ROAD_MIDDLE, 0.0f));
  }

  std::vector<RoadPiece> BuildRoad(const game::Course& course,
                                   std::span<const TintedStretch> tinted,
                                   float farthest) {
    RoadBuilder builder(course, tinted, farthest);
    std::vector<RoadPiece> pieces;
    // The last segment only closes the loop.
    for (std::size_t i = 0; i + 1 < course.segments.size(); ++i) {
      pieces.push_back(builder.Build(i));
    }
    return pieces;
  }

}  // namespace ace::render
