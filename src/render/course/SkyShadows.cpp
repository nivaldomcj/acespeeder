#include "render/course/SkyShadows.hpp"

#include "render/course/Scenery.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <map>
#include <numbers>

namespace ace::render {

  ThrownShadows ShadowsUnder(const Light& light, bool hasCourse) {
    // The light is never lower than half-way up.
    constexpr float LOWEST = 0.5f * std::numbers::sqrt2_v<float>;
    // What is left of a color, and how much of the sky's color is in that.
    constexpr float LEFT = 0.45f;
    constexpr float HUE = 0.5f;
    constexpr float REACH_OF_MACHINES = 1650.0f;
    constexpr float REACH = 12'000.0f;
    constexpr std::uint32_t PIXELS_OF_MACHINES = 1024;
    constexpr std::uint32_t PIXELS = 1536;

    math::Vector3 direction = light.direction;
    const float level = std::hypot(direction.x, direction.z);
    if (-direction.y < LOWEST) {
      const float to = std::sqrt(1.0f - LOWEST * LOWEST) / level;
      direction = {
          .x = to * direction.x,
          .y = -LOWEST,
          .z = to * direction.z,
      };
    }
    const Color& sky = light.above;
    const float most = std::max({sky.red, sky.green, sky.blue});
    const auto left = [most](float part) {
      return LEFT * (most > 0.0f ? std::lerp(1.0f, part / most, HUE) : 1.0f);
    };
    return {
        .direction = direction,
        .left =
            {
                .red = left(sky.red),
                .green = left(sky.green),
                .blue = left(sky.blue),
            },
        .reach = hasCourse ? REACH : REACH_OF_MACHINES,
        .pixels = hasCourse ? PIXELS : PIXELS_OF_MACHINES,
    };
  }

  std::vector<Vertex> CastersOf(const game::Course& course,
                                std::span<const RoadPiece> road,
                                bool hasBuildings, const ModelCache& models) {
    std::vector<Vertex> corners;
    for (const RoadPiece& piece : road) {
      corners.insert(corners.end(), piece.textured.begin(),
                     piece.textured.end());
      corners.insert(corners.end(), piece.plain.begin(), piece.plain.end());
    }
    if (!hasBuildings) {
      return corners;
    }
    std::map<int, assets::Model> read;
    for (const game::Building& building : course.buildings) {
      const auto [model, isNew] = read.try_emplace(building.model);
      if (isNew) {
        model->second =
            models.Read(std::format("build{}.x", building.model + 1));
      }
      const auto [position, orientation, scale] =
          PlaceBuilding(course, building);
      for (const assets::ModelTriangle& triangle : model->second.triangles) {
        for (const auto& [place, normal, u, v] : triangle.corners) {
          const math::Vector3 scaled{
              .x = scale.x * place.x,
              .y = scale.y * place.y,
              .z = scale.z * place.z,
          };
          corners.push_back(
              {.position = position + ToWorld(scaled, orientation)});
        }
      }
    }
    return corners;
  }

}  // namespace ace::render
