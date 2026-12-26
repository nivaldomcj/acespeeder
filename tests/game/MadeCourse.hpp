#pragma once

#include "game/course/Course.hpp"

#include <numbers>

namespace ace::tests {

  // The outline of a level road, 300 units wide, with the walls of its kind.
  inline game::CrossSection SectionOf(game::RoadKind kind) {
    constexpr float ROAD = 150.0f;
    const auto walls = [](float width, float height) {
      const float out = ROAD + width;
      return game::CrossSection{
          .x = {-out, -out, -out, -ROAD, ROAD, out, out, out},
          .y = {-150.0f, -150.0f, height, 0.0f, 0.0f, height, -150.0f, -150.0f},
      };
    };
    switch (kind) {
      case game::RoadKind::SLAB: {
        game::CrossSection section = walls(0.0f, -120.0f);
        section.y.front() = section.y.at(1) = -120.0f;
        section.y.at(6) = section.y.back() = -120.0f;
        return section;
      }
      case game::RoadKind::RAILS:
        return {
            .x = {-ROAD, -210.0f, -210.0f, -ROAD, ROAD, 210.0f, 210.0f, ROAD},
            .y = {0.0f, -30.0f, 30.0f, 0.0f, 0.0f, 30.0f, -30.0f, 0.0f},
        };
      case game::RoadKind::TUNNEL: {
        game::CrossSection section = walls(0.0f, 120.0f);
        section.y.front() = section.y.at(1) = 120.0f;
        section.y.at(6) = section.y.back() = 120.0f;
        return section;
      }
      case game::RoadKind::KERBS:
        return walls(30.0f, 30.0f);
      case game::RoadKind::HIGH_WALLS:
        return walls(50.0f, 100.0f);
      case game::RoadKind::GAP:
        return {
            .x =
                {
                    -190.0f,
                    -180.0f,
                    -170.0f,
                    -160.0f,
                    160.0f,
                    170.0f,
                    180.0f,
                    190.0f,
                },
        };
      case game::RoadKind::LOW_WALLS:
        return walls(60.0f, 20.0f);
    }
  }

  inline void SetKind(game::CourseSegment& segment, game::RoadKind kind) {
    segment.kind = kind;
    segment.startSection = SectionOf(kind);
    segment.endSection = segment.startSection;
    segment.surfaces.fill(kind == game::RoadKind::GAP ? 0 : 1);
  }

  // A course of our own: four quarter circles, more or less, that make a
  // level ring of this radius, driven clockwise seen from above. The first
  // one climbs over a hump and leans. The road is 300 units wide with walls
  // 20 high. Ours is too tight to be driven fast: cars fly off the hump.
  // The fly-by starts halfway along the last quarter.
  inline game::Course RingCourse(float radius = 1000.0f) {
    game::Course course{
        .laps = 1,
        .baseTime = 60.0,
        .playerStart = 3.5f,
        .rivalTime = 90.0f,
    };
    const auto add = [&](const math::Vector3& start,
                         const math::Vector3& control) {
      game::CourseSegment& segment = course.segments.emplace_back();
      segment.start = start;
      segment.control = control;
      segment.length = 8;
      SetKind(segment, game::RoadKind::LOW_WALLS);
    };
    add({.x = -radius}, {.x = -radius, .z = radius});
    add({.z = radius}, {.x = radius, .z = radius});
    add({.x = radius}, {.x = radius, .z = -radius});
    add({.z = -radius}, {.x = -radius, .z = -radius});
    add({.x = -radius}, {.x = -radius, .z = radius});
    course.segments.front().control.y = 0.4f * radius;
    course.segments.front().controlBank = std::numbers::pi_v<float> / 3.0f;
    return course;
  }

  // The ring with a floor as wide as the game's roads. Its first segment climbs
  // and banks in its bend, and its rows are as long as the game's.
  inline game::Course BankedBend() {
    constexpr float HALF = 250.0f;
    constexpr float MADE = 150.0f;
    game::Course course = RingCourse(3000.0f);
    // More than 10 units between its rows and the curve, as on half of the
    // game's courses.
    course.segments.front().control.y = 300.0f;
    course.segments.front().controlBank = 0.8f;
    for (game::CourseSegment& segment : course.segments) {
      segment.length = 16;
      segment.surfaces = {0, 1, 7, 9, 7, 1, 0, 0};
      for (game::CrossSection* section :
           {&segment.startSection, &segment.endSection}) {
        for (float& x : section->x) {
          x *= HALF / MADE;
        }
      }
    }
    return course;
  }

  // A ring wide enough to be driven at full speed (GamePlayer.hpp says how),
  // in some 370 ticks, on the walls now and then.
  inline game::Course WideRing() {
    return RingCourse(3000.0f);
  }

  // Three level segments of one kind in a row, each so long, towards z and
  // 1,000 up in the world. The road goes on from the start after them,
  // though that is somewhere else. The fly-by starts halfway along the
  // last.
  inline game::Course StraightCourse(
      game::RoadKind kind = game::RoadKind::LOW_WALLS,
      float length = 10'000.0f) {
    constexpr float HEIGHT = 1000.0f;
    game::Course course{
        .laps = 1,
        .baseTime = 60.0,
        .playerStart = 2.5f,
        .rivalTime = 90.0f,
    };
    for (int i = 0; i < 4; ++i) {
      const float z = static_cast<float>(i) * length;
      game::CourseSegment& segment = course.segments.emplace_back();
      segment.start = {.y = HEIGHT, .z = z};
      segment.control = {.y = HEIGHT, .z = z + 0.5f * length};
      segment.length = 50;
      SetKind(segment, kind);
    }
    return course;
  }

}  // namespace ace::tests
