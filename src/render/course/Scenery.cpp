#include "render/course/Scenery.hpp"

#include "game/base/Ticks.hpp"
#include "game/course/Road.hpp"
#include "math/numbers/Trigonometry.hpp"

#include <array>

namespace ace::render {

  namespace {

    using game::PlaceOnRoad;
    using game::ROAD_MIDDLE;

    Placement AboveStart(const game::Course& course, float height,
                         float scale) {
      const game::RoadPlace place = PlaceOnRoad(0.0f, ROAD_MIDDLE, height);
      return {
          .position = PositionInWorld(course, place),
          .orientation = RoadOrientation(course, place),
          .scale = {.x = scale, .y = scale, .z = scale},
      };
    }

  }  // namespace

  Placement PlaceGate(const game::Course& course, const game::Gate& gate,
                      float ticks) {
    const game::RoadPlace place =
        PlaceOnRoad(gate.position, ROAD_MIDDLE, gate.height);
    const math::Orientation base = gate.followsSlope
                                       ? RoadOrientation(course, place)
                                       : UprightOrientation(course, place);
    return {
        .position = PositionInWorld(course, place),
        .orientation = math::AroundZ(gate.spin * ticks) * base,
        .scale = gate.scale,
    };
  }

  Placement PlaceBuilding(const game::Course& course,
                          const game::Building& building) {
    // As the original rounds a full circle.
    constexpr float FULL_TURN = 6.28f;
    const game::RoadPlace place =
        PlaceOnRoad(building.position, ROAD_MIDDLE, 0.0f);
    const math::Orientation road = UprightOrientation(course, place);
    math::Vector3 position =
        PositionInWorld(course, place) + building.sideways * road.right;
    position.y = 0.0f;
    return {
        .position = position,
        .orientation = math::AroundY(building.turn * FULL_TURN) * road,
        .scale = building.scale,
    };
  }

  Placement PlaceStartSign(const game::Course& course) {
    return AboveStart(course, 180.0f, 100.0f);
  }

  Placement PlaceStartBar(const game::Course& course) {
    return AboveStart(course, -90.0f, 500.0f);
  }

  Placement StillSearchlight(const game::Course& course,
                             const Searchlight& light) {
    const game::RoadPlace place =
        PlaceOnRoad(light.position, ROAD_MIDDLE, 0.0f);
    math::Vector3 position =
        PositionInWorld(course, place) +
        light.sideways * UprightOrientation(course, place).right;
    position.y = 0.0f;
    return {.position = position, .orientation = math::AroundY(light.turn)};
  }

  Placement PlaceSearchlight(const game::Course& course,
                             const Searchlight& light, float ticks) {
    constexpr float PHASE_PER_TICK = 0.02f;
    Placement placement = StillSearchlight(course, light);
    const auto sway =
        static_cast<float>(math::Sin(light.phase + PHASE_PER_TICK * ticks));
    placement.orientation =
        math::AroundX(SEARCHLIGHT_SWAY * sway) * placement.orientation;
    return placement;
  }

  std::vector<Vertex> BuildPads(const game::Course& course) {
    constexpr float HEIGHT = 5.0f;
    constexpr float FLOOR = 3.0f;
    constexpr float CELL = 0.25f;
    std::vector<Vertex> corners;
    for (const game::TrackZone& zone : course.zones) {
      const auto corner = [&](bool far, bool right) {
        // A zone can reach past either end of its segment.
        const float position =
            static_cast<float>(zone.segment) + (far ? zone.end : zone.begin);
        const float across = FLOOR + (right ? zone.right : zone.left);
        return Vertex{
            .position =
                PositionInWorld(course, PlaceOnRoad(position, across, HEIGHT)),
            .u = right ? CELL : 0.0f,
            .v = far ? 0.0f : CELL,
        };
      };
      const Vertex farLeft = corner(true, false);
      const Vertex nearRight = corner(false, true);
      corners.insert(corners.end(), {
                                        farLeft,
                                        corner(true, true),
                                        nearRight,
                                        farLeft,
                                        nearRight,
                                        corner(false, false),
                                    });
    }
    return corners;
  }

  Fog RaceHaze(const Color& horizon) {
    return {
        .color = horizon,
        .start = 6000.0f,
        .end = 60'000.0f,
        .isAllAround = true,
    };
  }

  Look PadLook(float ticks) {
    constexpr float TIME_PER_PICTURE = 12.0f;
    const int picture = static_cast<int>(ticks * game::SCREEN_TIME_PER_TICK /
                                         TIME_PER_PICTURE) %
                        16;
    const int row = picture / 4;
    return {
        .blend = Blend::ADD,
        .moveU = 0.25f * static_cast<float>(picture % 4),
        .moveV = 0.25f * static_cast<float>(row),
    };
  }

}  // namespace ace::render
