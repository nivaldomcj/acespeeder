#pragma once

#include "game/base/Fingerprint.hpp"
#include "game/course/Course.hpp"

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace ace::game {

  // The original's courses.
  constexpr int COURSES = STAGES * COURSES_PER_STAGE;
  constexpr int REMIX_COURSES = REMIX_STAGES * REMIX_COURSES_PER_STAGE;
  // Both games', with as many places for each stage as any has courses: the
  // remix's stages leave two free.
  constexpr int COURSE_PLACES = ALL_STAGES * COURSES_PER_STAGE;
  constexpr int MACHINES = 8;

  // How sharply a machine turns, in percent of the original's, which all turn
  // alike.
  constexpr int ORIGINAL_STEERING = 100;

  // How strong a machine is, where that isn't the original's.
  struct MachineStrength {
    float topThrust = 0.0f;
    // What a boost pad and a jump add to its velocity in each tick.
    float boost = 0.0f;
    float jump = 0.0f;

    void AddTo(Fingerprint& fingerprint) const {
      fingerprint.Add(topThrust);
      fingerprint.Add(boost);
      fingerprint.Add(jump);
    }

    bool operator==(const MachineStrength&) const = default;
  };

  // Which course; both count from 0.
  struct CourseNumber {
    int stage = 0;
    int course = 0;

    // From 0 to 35, stage by stage, and on through the places of the
    // remix's, and back.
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
  using CourseSet = std::bitset<static_cast<std::size_t>(COURSE_PLACES)>;

  enum class RaceMode : std::uint8_t {
    // The courses of a stage in a row.
    RACING,
    PRACTICE,
    // Plays back a race from its file.
    REPLAY,
  };

  constexpr int FULL_RETRIES = 5;
  constexpr float FULL_POWER = 100.0f;

  // Seconds, for a time not set yet. Original: 0x408f3feb851eb852, and
  // 0x4479ff5c as a float.
  constexpr double NO_TIME = 999.99;

  // What one race hands on to the next. Original: 0x454718.
  struct RaceSetup {
    RaceMode mode = RaceMode::RACING;
    CourseNumber course;
    // Counts from 0.
    int machine = 0;
    // How sharply it turns in the player's hands, or in the replay's.
    int steeringPercent = ORIGINAL_STEERING;
    // How strong it is there; without it, as strong as the original's.
    std::optional<MachineStrength> strength;
    // A replay that the attract mode shows, not one the player picked.
    bool isAttract = false;
    // Only Racing uses these two up.
    int retries = FULL_RETRIES;
    float power = FULL_POWER;
    // Racing's time on each of the stage's courses so far, in seconds.
    // Original: 0x454728.
    std::array<float, COURSES_PER_STAGE> courseTimes = NoTimes();

    void AddTo(Fingerprint& fingerprint) const {
      fingerprint.Add(static_cast<int>(mode));
      fingerprint.Add(course.Index());
      fingerprint.Add(machine);
      fingerprint.Add(steeringPercent);
      if (strength) {
        strength->AddTo(fingerprint);
      }
      fingerprint.Add(isAttract);
      fingerprint.Add(retries);
      fingerprint.Add(power);
      for (const float time : courseTimes) {
        fingerprint.Add(time);
      }
    }

    bool operator==(const RaceSetup&) const = default;

  private:
    static constexpr std::array<float, COURSES_PER_STAGE> NoTimes() {
      std::array<float, COURSES_PER_STAGE> times{};
      times.fill(static_cast<float>(NO_TIME));
      return times;
    }
  };

}  // namespace ace::game
