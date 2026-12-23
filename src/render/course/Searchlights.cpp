#include "render/course/Searchlights.hpp"

#include "game/course/Road.hpp"
#include "math/space/Orientation.hpp"
#include "render/course/Scenery.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <span>

namespace ace::render {

  namespace {

    using game::Course;
    using game::CourseSegment;
    using game::Searchlight;
    using math::Vector3;

    // How close to a road a beam may come, which is also how far apart the
    // points are that stand for the road.
    constexpr float CLEARANCE = 100.0f;

    // Points all over the road, its walls and roofs too.
    std::vector<Vector3> PointsOn(const Course& course) {
      std::vector<Vector3> points;
      const auto stepsFor = [](float length) {
        return static_cast<int>(std::ceil(length / CLEARANCE));
      };
      // The last segment only closes the loop.
      for (std::size_t i = 0; i + 1 < course.segments.size(); ++i) {
        const CourseSegment& segment = course.segments.at(i);
        const auto at = [&](float along, float across) {
          game::RoadPlace place = game::PlaceOnRoad(0.0f, across, 0.0f);
          place.segment = static_cast<int>(i);
          place.along = along;
          return PositionInWorld(course, place);
        };
        // The curve is no longer than the way over its control point.
        const Vector3& end = course.segments.at(i + 1).start;
        const int rows = stepsFor(Length(segment.control - segment.start) +
                                  Length(end - segment.control));
        for (std::size_t lane = 0; lane + 1 < segment.startSection.x.size();
             ++lane) {
          if (segment.surfaces.at(lane) == 0) {
            continue;
          }
          const auto left = static_cast<float>(lane);
          const int columns = std::max({
              1,
              stepsFor(Length(at(0.0f, left + 1.0f) - at(0.0f, left))),
              stepsFor(Length(at(1.0f, left + 1.0f) - at(1.0f, left))),
          });
          for (int row = 0; row <= rows; ++row) {
            for (int column = 0; column <= columns; ++column) {
              points.push_back(
                  at(static_cast<float>(row) / static_cast<float>(rows),
                     left + static_cast<float>(column) /
                                static_cast<float>(columns)));
            }
          }
        }
      }
      return points;
    }

    // Whether a beam comes near the point while it sways.
    bool Reaches(const Placement& beam, const Vector3& point) {
      const Vector3 there = ToLocal(point - beam.position, beam.orientation);
      if (Length(there) > BEAM_LENGTH + CLEARANCE) {
        return false;
      }
      // It sways about its own x axis: the nearest it comes is when it leans
      // as the point lies, or as far as it goes that way.
      const float lean = std::clamp(std::atan2(there.z, there.y),
                                    -SEARCHLIGHT_SWAY, SEARCHLIGHT_SWAY);
      const float along = there.z * std::sin(lean) + there.y * std::cos(lean);
      const float beside = there.z * std::cos(lean) - there.y * std::sin(lean);
      const float onBeam = std::clamp(along, 0.0f, BEAM_LENGTH);
      const float wide = BEAM_RADIUS * onBeam / BEAM_LENGTH;
      return std::hypot(there.x, beside, along - onBeam) < wide + CLEARANCE;
    }

  }  // namespace

  std::vector<Searchlight> KeepOffTheRoad(
      const Course& course, std::span<const Searchlight> searchlights) {
    const std::vector<Vector3> road = PointsOn(course);
    const auto isClear = [&](const Searchlight& light) {
      const Placement beam = StillSearchlight(course, light);
      return std::ranges::none_of(
          road, [&](const Vector3& point) { return Reaches(beam, point); });
    };
    // The ways to sway: that of the pick first, and then on around. Half a
    // turn is all there is, as it sways to both sides.
    const auto turned = [&](Searchlight light) -> std::optional<Searchlight> {
      constexpr int WAYS = 12;
      constexpr float STEP = std::numbers::pi_v<float> / WAYS;
      for (int way = 0; way < WAYS; ++way) {
        if (isClear(light)) {
          return light;
        }
        light.turn += STEP;
      }
      return std::nullopt;
    };
    // Where it is, or else as few steps from there as it takes, away from
    // its road or towards it.
    const auto cleared =
        [&](const Searchlight& light) -> std::optional<Searchlight> {
      constexpr int MOST_STEPS = 32;
      constexpr float STEP = 250.0f;
      const float outwards = std::copysign(STEP, light.sideways);
      for (int steps = 0; steps <= MOST_STEPS; ++steps) {
        for (const float way : {outwards, -outwards}) {
          Searchlight moved = light;
          moved.sideways += static_cast<float>(steps) * way;
          if (const auto found = turned(moved)) {
            return found;
          }
        }
      }
      return std::nullopt;
    };
    std::vector<Searchlight> clear;
    clear.reserve(searchlights.size());
    for (const Searchlight& light : searchlights) {
      if (const auto found = cleared(light)) {
        clear.push_back(*found);
      }
    }
    return clear;
  }

  std::vector<Vertex> BuildBeam() {
    constexpr int COLUMNS = 16;
    constexpr int ROWS = 8;
    // As bright all together as the original's, whose sides are all alike.
    constexpr float BRIGHTEST = 1.5f;
    const auto corner = [](int column, int row) {
      // From -1 at its left side to 1 at its right one, and up to 1.
      const float beside = 2.0f * static_cast<float>(column) / COLUMNS - 1.0f;
      const float up = static_cast<float>(row) / ROWS;
      const float left = 1.0f - beside * beside;
      const float light = BRIGHTEST * left * left;
      return Vertex{
          .position = {.x = beside * up, .y = up},
          // The texture goes once around the original's cone, half of which
          // one sees, and is dark at both ends.
          .u = 0.5f + 0.25f * beside,
          .v = 1.0f - up,
          .color = {.red = light, .green = light, .blue = light},
      };
    };
    std::vector<Vertex> corners;
    for (int row = 0; row < ROWS; ++row) {
      for (int column = 0; column < COLUMNS; ++column) {
        const Vertex nearLeft = corner(column, row);
        const Vertex farRight = corner(column + 1, row + 1);
        corners.insert(corners.end(), {
                                          nearLeft,
                                          corner(column, row + 1),
                                          farRight,
                                          nearLeft,
                                          farRight,
                                          corner(column + 1, row),
                                      });
      }
    }
    return corners;
  }

  Placement TurnedTo(const Vector3& viewer, Placement beam) {
    const Vector3& up = beam.orientation.up;
    const Vector3 away = beam.position - viewer;
    const Vector3 ahead = away - Dot(away, up) * up;
    // Any side will do for one who looks right along it.
    if (Length(ahead) > 0.0f) {
      const Vector3 forward = Normalized(ahead);
      beam.orientation = {
          .right = Cross(up, forward),
          .up = up,
          .forward = forward,
      };
    }
    return beam;
  }

}  // namespace ace::render
