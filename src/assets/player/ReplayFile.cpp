#include "assets/player/ReplayFile.hpp"

#include "assets/files/TextLines.hpp"
#include "game/course/RaceSetup.hpp"

#include <cstddef>
#include <format>
#include <iterator>
#include <ranges>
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

    // The lines after the runs, where the original no longer reads. The
    // first has a number in percent, the second the machine's top thrust, its
    // boost and its jump.
    constexpr std::string_view STEERING = "steering ";
    constexpr std::string_view STRENGTH = "strength ";
    // Ticks without the brake and ticks with it, in turn, up to the last one
    // with it.
    constexpr std::string_view BRAKES = "brakes ";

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

    // The percent in its line.
    int ToSteering(const TextLines& lines) {
      constexpr int LEAST = 10;
      constexpr int MOST = 1000;
      const int percent =
          lines.ToInt(Trim(lines.Line().substr(STEERING.size())));
      if (percent < LEAST || percent > MOST) {
        lines.Fail("no car steers like this");
      }
      return percent;
    }

    // The strength in its line.
    game::MachineStrength ToStrength(const TextLines& lines) {
      // Far past what any machine has; no machine drives without a thrust.
      constexpr float LEAST_THRUST = 0.1f;
      constexpr float MOST_THRUST = 10.0f;
      constexpr float MOST_PUSH = 100.0f;
      const std::vector<std::string_view> words = lines.Words();
      if (words.size() != 4) {
        lines.Fail("not a machine's strength");
      }
      const game::MachineStrength strength{
          .topThrust = lines.ToFloat(words.at(1)),
          .boost = lines.ToFloat(words.at(2)),
          .jump = lines.ToFloat(words.at(3)),
      };
      const auto isWithin = [](float value, float least, float most) {
        return value >= least && value <= most;
      };
      if (!isWithin(strength.topThrust, LEAST_THRUST, MOST_THRUST) ||
          !isWithin(strength.boost, 0.0f, MOST_PUSH) ||
          !isWithin(strength.jump, 0.0f, MOST_PUSH)) {
        lines.Fail("no machine is as strong as this");
      }
      return strength;
    }

    // Puts the brake, from its line, into the ticks.
    void Brake(const TextLines& lines, std::vector<game::CarInput>& ticks) {
      std::size_t tick = 0;
      bool isBraking = false;
      for (const std::string_view word : lines.Words() | std::views::drop(1)) {
        const int length = lines.ToInt(word);
        // Only a race that starts with the brake has nothing before it.
        if (length < (tick == 0 && !isBraking ? 0 : 1) ||
            static_cast<std::size_t>(length) > ticks.size() - tick) {
          lines.Fail("not a run of the brake");
        }
        for (int i = 0; i < length; ++i) {
          ticks.at(tick).brake = isBraking;
          ++tick;
        }
        isBraking = !isBraking;
      }
      if (isBraking) {
        lines.Fail("ticks without the brake at the end");
      }
    }

    std::string ToBrakes(const std::vector<game::CarInput>& ticks) {
      std::string runs;
      std::size_t written = 0;
      bool isBraking = false;
      for (std::size_t tick = 0; tick <= ticks.size(); ++tick) {
        const bool brakes = tick < ticks.size() && ticks.at(tick).brake;
        if (brakes != isBraking) {
          std::format_to(std::back_inserter(runs), " {}", tick - written);
          written = tick;
          isBraking = brakes;
        }
      }
      return runs;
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
    bool hasMore = lines.Next();
    if (!hasMore) {
      return replay;
    }
    const bool hasSteering = lines.Line().starts_with(STEERING);
    if (hasSteering) {
      replay.steeringPercent = ToSteering(lines);
      hasMore = lines.Next();
    }
    const bool hasStrength = hasMore && lines.Line().starts_with(STRENGTH);
    if (hasStrength) {
      replay.strength = ToStrength(lines);
      hasMore = lines.Next();
    }
    const bool hasBrakes = hasMore && lines.Line().starts_with(BRAKES);
    if (hasBrakes) {
      Brake(lines, replay.ticks);
      hasMore = lines.Next();
    }
    if (hasMore) {
      lines.Fail(hasSteering || hasStrength || hasBrakes
                     ? "there is more than a replay in the file"
                     : "there are more runs than the file says");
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
    if (const auto& strength = replay.strength) {
      std::format_to(std::back_inserter(text), "{}{} {} {}\n", STRENGTH,
                     strength->topThrust, strength->boost, strength->jump);
    }
    if (const std::string brakes = ToBrakes(replay.ticks); !brakes.empty()) {
      std::format_to(std::back_inserter(text), "{}{}\n", BRAKES, Trim(brakes));
    }
    return text;
  }

}  // namespace ace::assets
