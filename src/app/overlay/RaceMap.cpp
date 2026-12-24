#include "app/overlay/RaceMap.hpp"

#include <cstddef>

namespace ace::app {

  std::optional<RaceMap> RaceMapOf(const game::RaceScreen& race,
                                   game::RaceMode mode, const CourseMap& map,
                                   float part, const Room& room) {
    using Phase = game::RaceScreen::Phase;
    if (race.CurrentPhase() != Phase::RACE &&
        race.CurrentPhase() != Phase::PAUSE) {
      return std::nullopt;
    }
    // As far from the side as the rest of the race's display.
    constexpr float EDGE = 20.0f;
    // Between the time of the last lap and the height of the machines left,
    // which can both be right beside it on a phone. A replay has its label
    // there, so its map is higher up, to the right of the lap's time.
    constexpr float BOTTOM = 449.0f;
    constexpr float BOTTOM_IN_REPLAY = 415.0f;
    const float bottom =
        mode == game::RaceMode::REPLAY ? BOTTOM_IN_REPLAY : BOTTOM;
    const float top = bottom - RaceMap::SIDE;
    const float right = room.Right(top, bottom) - EDGE;
    RaceMap shown{
        .place =
            {
                .left = right - RaceMap::SIDE,
                .top = top,
                .right = right,
                .bottom = bottom,
            },
        .machines = {},
    };
    for (int car = 0; car < game::CARS; ++car) {
      shown.machines.at(static_cast<std::size_t>(car)) =
          map.At(race.PictureOf(car, part).machine.position);
    }
    return shown;
  }

}  // namespace ace::app
