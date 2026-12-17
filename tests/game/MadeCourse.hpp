#pragma once

#include "game/Course.hpp"

#include <numbers>

namespace ace::tests {

  // A course of our own: four quarter circles, more or less, that make a
  // level ring 2,000 units across, driven clockwise seen from above. The
  // first one climbs over a hump and leans. The road is 300 units wide with
  // walls 50 high.
  inline game::Course RingCourse() {
    game::Course course{.laps = 1, .baseTime = 60.0};
    constexpr float SIDE = 1000.0f;
    const auto add = [&](const math::Vector3& start,
                         const math::Vector3& control) {
      game::CourseSegment& segment = course.segments.emplace_back();
      segment.start = start;
      segment.control = control;
      segment.length = 8;
      segment.startSection.x = {
          -150.0f, -150.0f, -90.0f, -30.0f, 30.0f, 90.0f, 150.0f, 150.0f,
      };
      segment.startSection.y = {
          50.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 50.0f,
      };
      segment.endSection = segment.startSection;
    };
    add({.x = -SIDE}, {.x = -SIDE, .z = SIDE});
    add({.z = SIDE}, {.x = SIDE, .z = SIDE});
    add({.x = SIDE}, {.x = SIDE, .z = -SIDE});
    add({.z = -SIDE}, {.x = -SIDE, .z = -SIDE});
    add({.x = -SIDE}, {.x = -SIDE, .z = SIDE});
    course.segments.front().control.y = 400.0f;
    course.segments.front().controlBank = std::numbers::pi_v<float> / 3.0f;
    return course;
  }

}  // namespace ace::tests
