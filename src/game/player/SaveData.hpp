#pragma once

#include "game/base/Fingerprint.hpp"
#include "game/course/Course.hpp"
#include "game/course/RaceSetup.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace ace::game {

  // How well a stage was run in Racing: A is the best.
  enum class Rank : std::uint8_t { A, B, C, D, E, F, NONE };

  constexpr int RANKS = 6;

  // The best a player has done on one course, in seconds.
  struct CourseRecord {
    double raceTime = NO_TIME;
    double lap = NO_TIME;

    bool operator==(const CourseRecord&) const = default;
  };

  // How large a window is inside its frame.
  struct WindowSize {
    int width = 0;
    int height = 0;

    bool operator==(const WindowSize&) const = default;
  };

  // Which shadows there are on a course. The original has one for the player's
  // machine alone, black and hard, right under it.
  enum class Shadows : std::uint8_t {
    OFF,
    // The original's, but for every machine.
    LEGACY,
    // Soft ones, on the road under each machine.
    SOFT,
    // Those, and the ones the machines throw in the light of their sky.
    MACHINES,
    // Buildings, gates, walls and bridges throw theirs too.
    EVERYTHING,
  };

  constexpr int SHADOW_KINDS = 5;

  // Whether anything throws its shadow in the light of the sky.
  constexpr bool AreThrown(Shadows shadows) {
    return shadows >= Shadows::MACHINES;
  }

  // The options, which the menu's settings change.
  struct Options {
    // How many values graphics and each screen size can take.
    static constexpr int GRAPHICS_LEVELS = 8;
    static constexpr int SCREEN_SIZES = 3;
    static constexpr int SMOOTHINGS = 3;

    // Which of the sky, the scenery and the lights are drawn: 0 for all
    // three, 7 for none.
    int graphics = 0;
    bool music = true;
    bool soundEffects = true;
    // Saved, but nothing reads it.
    int unused = 1;
    // 0 for 320 x 240, 1 for 640 x 480, 2 for 800 x 600: the size at the
    // start, and the one picked last, which the window has at once.
    int screenSize = 1;
    int chosenScreenSize = 1;
    // The rest is ours, and only settings.ini keeps it. Whether a gamepad or
    // a phone vibrates in a race.
    bool vibration = true;
    // Whether the picture is as wide as the window and not the original's
    // 4:3.
    bool widePicture = true;
    bool fullscreen = false;
    // Out of fullscreen.
    bool startsMaximized = false;
    // How smooth edges are, with nothing that flickers far away: 0 for
    // neither, as in the original, 1 for 2x, 2 for 4x.
    int smoothing = 1;
    // Whether flames, pads and lamps glow, and the flames light the road: a
    // part of the graphics option that the original doesn't have.
    bool glow = true;
    // Whether a race shows the small map of its course.
    bool showsMap = true;
    // Whether the game has our look, with enlarged textures, or the
    // original's.
    bool newLook = true;
    Shadows shadows = Shadows::MACHINES;
    // The window's size now when it isn't the one picked: in fullscreen,
    // maximized, or as the player has pulled it.
    std::optional<WindowSize> ownSize;

    bool operator==(const Options&) const = default;
  };

  // What the graphics option has drawn of a course's surroundings.
  struct Detail {
    bool sky = true;
    // The gates and the buildings.
    bool objects = true;
    // The searchlights.
    bool lights = true;
    // Ours: what shines glows and lights the road.
    bool glow = true;
    // Ours: the course and the machines have their sky's light. A part of the
    // new look (Options::newLook), not of this option.
    bool skyLight = true;
    // An option of its own.
    Shadows shadows = Shadows::MACHINES;

    bool operator==(const Detail&) const = default;
  };

  // Original: the switch in 0x417e50, and 0x41cc20 for the sky.
  Detail DetailOf(const Options& options);

  // The stage, counted from 0, whose rank opens a machine; none for the first
  // four, which are open from the start. The original opens all eight, and
  // its trial edition only those four, the others by a password. Original:
  // 0x420510, in Menu_Update.
  std::optional<int> StageOpening(int machine);

  // What the game keeps between runs: the progress in savedata.dat, the
  // remix's in savedata_remix.dat (docs/formats.md), the options in
  // settings.ini beside them. Original: 0x454718 and on, the parts its
  // savedata.dat holds.
  struct SaveData {
    std::array<CourseRecord, COURSE_PLACES> records{};
    std::array<Rank, ALL_STAGES> bestRanks = NoRanks();
    // Where the attract mode goes next: among the original's courses, and
    // among the remix's twelve, each counted from 0.
    int attractCourse = 0;
    int attractRemixCourse = 0;
    int attractMachine = 0;
    Options options;

    // Whether Racing and Practice can be run on a stage: the first, and
    // each whose stage before has a rank, the remix's after the original's
    // last. One of the remix's with a rank of its own stays open: the two
    // games' ranks are in two files, and one can be there without the other.
    // Replay needs only the replays. Original: 0x420510, in Menu_Update.
    [[nodiscard]] bool IsOpen(int stage) const;

    // Whether Racing and Practice can be run in a machine: from the start,
    // or once its stage has a rank. Replay takes any.
    [[nodiscard]] bool HasMachine(int machine) const;

    // Whether each of the original's stages has a rank. The remix's don't
    // count.
    [[nodiscard]] bool HasFinishedOriginal() const;

    [[nodiscard]] const CourseRecord& RecordOf(CourseNumber course) const;

    // Keeps whichever is less than the best so far. Original: 0x419a20.
    void Keep(CourseNumber course, double raceTime, double lap);

    // Keeps the rank if it is better than the best so far.
    void Keep(int stage, Rank rank);

    void AddTo(Fingerprint& fingerprint) const;

    bool operator==(const SaveData&) const = default;

  private:
    [[nodiscard]] bool HasRank(int stage) const;

    static constexpr std::array<Rank, ALL_STAGES> NoRanks() {
      std::array<Rank, ALL_STAGES> ranks{};
      ranks.fill(Rank::NONE);
      return ranks;
    }
  };

  // The rank of a stage run in Racing, from the times of its courses and
  // the retries and power left at its end: the times' sum over the
  // stage's par gives A to F; then retries x 100 + power over 400 gives one
  // better and under 200 one worse. As the power is at most 100, that is
  // four retries left or more for the better, and for the worse one retry
  // with some power lost, or none. Original: 0x419b00.
  Rank RankStage(int stage,
                 const std::array<float, COURSES_PER_STAGE>& courseTimes,
                 int retries, float power);

  // The par of each stage, in seconds: the sum of its courses' base times.
  // The remix's is the sum of their time limits, half as much again: who
  // finishes a stage there is always under it.
  float ParOf(int stage);

}  // namespace ace::game
