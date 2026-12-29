#include "assets/player/ReplayFile.hpp"

#include "assets/files/TextLines.hpp"
#include "game/course/RaceSetup.hpp"

#include <cstddef>
#include <format>
#include <iterator>
#include <string>
#include <vector>

namespace ace::assets {

  namespace {

    // An hour. Races last two minutes; a damaged file could ask for days.
    constexpr std::size_t MOST_TICKS = 110'000;

    // An input's code is the sum of what is held.
    constexpr int LEFT = 1;
    constexpr int RIGHT = 2;
    constexpr int BUTTON = 4;
    // A run of ticks with the same input is their number times this, and
    // the code.
    constexpr int RUN = 10;

    // The line after the runs, with a number in percent.
    constexpr std::string_view STEERING = "steering ";

    int ToCode(const game::CarInput& input) {
      return (input.button ? BUTTON : 0) + (input.right ? RIGHT : 0) +
             (input.left ? LEFT : 0);
    }

    game::CarInput ToInput(int code) {
      return {
          .button = code / BUTTON % 2 == 1,
          .left = code / LEFT % 2 == 1,
          .right = code / RIGHT % 2 == 1,
      };
    }

    // The percent in the line after the runs.
    int ToSteering(const TextLines& lines) {
      constexpr int LEAST = 10;
      constexpr int MOST = 1000;
      const std::string_view line = lines.Line();
      if (!line.starts_with(STEERING)) {
        lines.Fail("there are more runs than the file says");
      }
      const int percent = lines.ToInt(Trim(line.substr(STEERING.size())));
      if (percent < LEAST || percent > MOST) {
        lines.Fail("no car steers like this");
      }
      return percent;
    }

  }  // namespace

  game::Replay ReadReplay(std::string_view text, std::string_view fileName) {
    constexpr int CODES = 8;
    TextLines lines(text, fileName);
    const auto next = [&lines] {
      if (!lines.Next()) {
        lines.Fail("the file ends too early");
      }
      return lines.Line();
    };
    game::Replay replay;
    replay.machine = lines.ToInt(next());
    if (replay.machine < 0 || replay.machine >= game::MACHINES) {
      lines.Fail("there is no such machine");
    }
    replay.seconds = lines.ToDouble(next());
    const int runs = lines.ToInt(next());
    if (runs < 0) {
      lines.Fail("there can't be fewer than 0 runs");
    }
    for (int i = 0; i < runs; ++i) {
      const int run = lines.ToInt(next());
      if (run < 0 || run % RUN >= CODES) {
        lines.Fail("not a run of inputs");
      }
      const auto length = static_cast<std::size_t>(run / RUN);
      if (length > MOST_TICKS - replay.ticks.size()) {
        lines.Fail("the replay is too long");
      }
      replay.ticks.insert(replay.ticks.end(), length, ToInput(run % RUN));
    }
    if (lines.Next()) {
      replay.steeringPercent = ToSteering(lines);
      if (lines.Next()) {
        lines.Fail("there is more than a replay in the file");
      }
    }
    return replay;
  }

  std::string WriteReplay(const game::Replay& replay) {
    // The original keeps a run in 16 bits.
    constexpr int LONGEST = 3276;
    struct Run {
      int code = 0;
      int length = 0;
    };
    std::vector<Run> runs;
    for (const game::CarInput& input : replay.ticks) {
      const int code = ToCode(input);
      if (runs.empty() || runs.back().code != code ||
          runs.back().length == LONGEST) {
        runs.push_back({.code = code});
      }
      ++runs.back().length;
    }
    std::string text = std::format("{}\n{:.6f}\n{}\n", replay.machine,
                                   replay.seconds, runs.size());
    for (const Run& run : runs) {
      std::format_to(std::back_inserter(text), "{}\n",
                     run.length * RUN + run.code);
    }
    if (replay.steeringPercent != game::ORIGINAL_STEERING) {
      std::format_to(std::back_inserter(text), "{}{}\n", STEERING,
                     replay.steeringPercent);
    }
    return text;
  }

}  // namespace ace::assets
