#include "assets/ReplayFile.hpp"

#include "assets/TextLines.hpp"
#include "game/RaceSetup.hpp"

#include <cstddef>

namespace ace::assets {

  namespace {

    // An hour. Races last two minutes; a damaged file could ask for days.
    constexpr std::size_t MOST_TICKS = 110'000;

    game::CarInput ToInput(int code) {
      constexpr int LEFT = 1;
      constexpr int RIGHT = 2;
      constexpr int BUTTON = 4;
      return {
          .button = code / BUTTON % 2 == 1,
          .left = code / LEFT % 2 == 1,
          .right = code / RIGHT % 2 == 1,
      };
    }

  }  // namespace

  game::Replay ReadReplay(std::string_view text, std::string_view fileName) {
    constexpr int CODES = 8;
    constexpr int RUN = 10;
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
      lines.Fail("there are more runs than the file says");
    }
    return replay;
  }

}  // namespace ace::assets
