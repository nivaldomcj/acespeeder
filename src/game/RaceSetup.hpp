#pragma once

#include "game/Course.hpp"
#include "game/Fingerprint.hpp"

#include <bitset>
#include <cstddef>
#include <cstdint>

namespace ace::game {

  constexpr int COURSES = STAGES * COURSES_PER_STAGE;
  constexpr int MACHINES = 8;

  // Which course; both count from 0.
  struct CourseNumber {
    int stage = 0;
    int course = 0;

    // From 0 to 35, stage by stage, and back.
    [[nodiscard]] constexpr int Index() const {
      return stage * COURSES_PER_STAGE + course;
    }
    static constexpr CourseNumber At(int index) {
      return {
          .stage = index / COURSES_PER_STAGE,
          .course = index % COURSES_PER_STAGE,
      };
    }

    bool operator==(const CourseNumber&) const = default;
  };

  // Some of the courses, by their index.
  using CourseSet = std::bitset<static_cast<std::size_t>(COURSES)>;

  enum class RaceMode : std::uint8_t {
    // The six courses of a stage in a row.
    RACING,
    PRACTICE,
    // Plays back a race from its file.
    REPLAY,
  };

  constexpr int FULL_RETRIES = 5;
  constexpr float FULL_POWER = 100.0f;

  // What one race hands on to the next. Original: 0x454718.
  struct RaceSetup {
    RaceMode mode = RaceMode::RACING;
    CourseNumber course;
    // Counts from 0.
    int machine = 0;
    // Only Racing uses these two up.
    int retries = FULL_RETRIES;
    float power = FULL_POWER;

    void AddTo(Fingerprint& fingerprint) const {
      fingerprint.Add(static_cast<int>(mode));
      fingerprint.Add(course.Index());
      fingerprint.Add(machine);
      fingerprint.Add(retries);
      fingerprint.Add(power);
    }

    bool operator==(const RaceSetup&) const = default;
  };

}  // namespace ace::game
