#pragma once

#include "game/Game.hpp"
#include "game/base/Controls.hpp"
#include "game/base/FixedTimestep.hpp"
#include "game/course/Course.hpp"
#include "game/course/RaceSetup.hpp"
#include "game/race/Replay.hpp"

#include <chrono>
#include <functional>
#include <optional>

namespace ace::game {

  // Runs a game in real time: turns the time between two pictures into
  // ticks and brings the game its controls, its courses and its replays.
  class GameRunner {
  public:
    // Asked once for each tick.
    using TakeControls = std::function<ControlSet()>;
    using LoadCourse = std::function<Course(const CourseNumber&)>;
    // None when the replay is gone or damaged.
    using LoadReplay =
        std::function<std::optional<Replay>(const CourseNumber&)>;

    // Called after each tick: what it sounds like is gone with the next.
    using TickDone = std::function<void()>;

    GameRunner();

    // Runs the ticks that are due after this much more time. When the game
    // needs a course or a replay, loads it, drops the time still owed and
    // returns true: the caller's clock starts anew too, so that loading is
    // never made up for with extra ticks.
    bool Advance(Game& game, std::chrono::nanoseconds time,
                 const TakeControls& takeControls, const LoadCourse& loadCourse,
                 const LoadReplay& loadReplay, const TickDone& tickDone = {});

    // How much of the next tick has gone by, from 0 to just under 1.
    [[nodiscard]] float Fraction() const;

    // Forgets the time that has not made a whole tick yet.
    void Reset();

  private:
    FixedTimestep timestep;
  };

}  // namespace ace::game
