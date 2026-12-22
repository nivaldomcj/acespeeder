#pragma once

#include "math/space/Vector3.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ace::game {

  // The original's stages.
  constexpr int STAGES = 6;
  // The most courses a stage has: the original's have them all.
  constexpr int COURSES_PER_STAGE = 6;
  // The remix's, which follow on from the original's for a player who has
  // both games.
  constexpr int REMIX_STAGES = 3;
  constexpr int REMIX_COURSES_PER_STAGE = 4;
  constexpr int ALL_STAGES = STAGES + REMIX_STAGES;

  // Whether a stage, counted from 0, is one of the remix's.
  constexpr bool IsRemix(int stage) {
    return stage >= STAGES;
  }

  // Which of its own game's stages it is, counted from 0: the remix's count
  // from there again.
  constexpr int StageInItsGame(int stage) {
    return IsRemix(stage) ? stage - STAGES : stage;
  }

  constexpr int CoursesIn(int stage) {
    return IsRemix(stage) ? REMIX_COURSES_PER_STAGE : COURSES_PER_STAGE;
  }

  enum class RoadKind : std::uint8_t {
    LOW_WALLS,
    // No walls: cars can fall off its sides.
    SLAB,
    // Two rails with nothing in between. They pull cars towards them, from
    // above and from below.
    RAILS,
    // Closed above too.
    TUNNEL,
    KERBS,
    HIGH_WALLS,
    // No road at all, only the way to the next segment.
    GAP,
  };

  // The outline of the road at one place, from left to right, in world
  // units from the road's middle.
  struct CrossSection {
    static constexpr std::size_t CORNERS = 8;
    std::array<float, CORNERS> x{};
    std::array<float, CORNERS> y{};

    bool operator==(const CrossSection&) const = default;
  };

  // A stretch of road, curved like a quadratic Bezier: from start, pulled
  // towards control, to the next segment's start.
  struct CourseSegment {
    math::Vector3 start;
    math::Vector3 control;
    // The road's tilt in radians.
    float startBank = 0.0f;
    float controlBank = 0.0f;
    // About the length in road units; zones and speeds use it.
    int length = 0;
    // The kind of road the two outlines and the surfaces were made for.
    RoadKind kind = RoadKind::LOW_WALLS;
    CrossSection startSection;
    CrossSection endSection;
    // What each edge of the outline is made of.
    std::array<int, CrossSection::CORNERS> surfaces{};
    // The outline or the kind changes between this segment and the one
    // before it, or the one after it, so the road has an open end there.
    bool startsDifferent = false;
    bool endsDifferent = false;

    bool operator==(const CourseSegment&) const = default;
  };

  // A place on the road: so far along a segment, so far across its lanes.
  struct RoadPlace {
    int segment = 0;
    float along = 0.0f;
    int lane = 0;
    float across = 0.0f;
    float height = 0.0f;

    bool operator==(const RoadPlace&) const = default;
  };

  enum class ZoneKind : std::uint8_t { BOOST, JUMP, RAMP };

  // The curve that carries a car off a ramp: from where it entered the
  // zone, pulled towards control, to landing, in this many ticks.
  struct RampFlight {
    float ticks = 0.0f;
    RoadPlace control;
    RoadPlace landing;

    bool operator==(const RampFlight&) const = default;
  };

  // A part of the road that acts on the cars (docs/original.md).
  struct TrackZone {
    ZoneKind kind = ZoneKind::BOOST;
    int segment = 0;
    // Along the segment, from 0 to 1; a zone can reach past either end.
    float begin = 0.0f;
    float end = 0.0f;
    // Across the road, from the zone's left edge to its right one.
    float left = 0.0f;
    float right = 0.0f;
    // Only for ramps.
    RampFlight flight;

    bool operator==(const TrackZone&) const = default;
  };

  // An arch over the road.
  struct Gate {
    // Counts from 0: model 0 is gate1.x.
    int model = 0;
    // Segment + how far along it.
    float position = 0.0f;
    // Leans with the road's slope instead of standing upright.
    bool followsSlope = false;
    // How much it turns each tick, in radians.
    float spin = 0.0f;
    float height = 0.0f;
    math::Vector3 scale;

    bool operator==(const Gate&) const = default;
  };

  struct Building {
    // Counts from 0: model 0 is build1.x.
    int model = 0;
    // Segment + how far along it.
    float position = 0.0f;
    // World units from the road's middle. It stands at height 0.
    float sideways = 0.0f;
    // How far it is turned about its own axis: 0.25 is a quarter turn.
    float turn = 0.0f;
    math::Vector3 scale;

    bool operator==(const Building&) const = default;
  };

  // Everything the original's code builds for one course.
  struct Course {
    int laps = 0;
    // Seconds. The race's time limit is 1.5 times this.
    double baseTime = 0.0;
    // Where the player's car starts: segment + how far along it.
    float playerStart = 0.0f;
    // Seconds; with the base time it sets how far ahead the other cars
    // start.
    float rivalTime = 0.0f;
    // Which of the three skies, grounds and road textures.
    int scenerySet = 0;
    int music = 0;
    int camera = 0;

    // The road is a closed loop. The last segment only closes it: it
    // starts where the first one does, but its bank can be a full turn
    // away and its outline can differ.
    std::vector<CourseSegment> segments;
    std::vector<TrackZone> zones;
    std::vector<Gate> gates;
    std::vector<Building> buildings;

    bool operator==(const Course&) const = default;
  };

}  // namespace ace::game
