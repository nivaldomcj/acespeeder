#include "app/overlay/RaceMap.hpp"

#include <cstddef>

namespace ace::app {

  render::Rectangle MapPlace(game::RaceMode mode, const Room& room) {
    // As far from the side as the rest of the race's display.
    constexpr float RIGHT = render::SCREEN_WIDTH - 20.0f;
    // Between the time of the last lap and the height of the machines left,
    // which can both be right beside it on a phone. A replay has its label
    // there, so its map is higher up, to the right of the lap's time.
    constexpr float BOTTOM = 449.0f;
    constexpr float BOTTOM_IN_REPLAY = 415.0f;
    const float bottom =
        mode == game::RaceMode::REPLAY ? BOTTOM_IN_REPLAY : BOTTOM;
    return room.AtRight({
        .left = RIGHT - RaceMap::SIDE,
        .top = bottom - RaceMap::SIDE,
        .right = RIGHT,
        .bottom = bottom,
    });
  }

  std::optional<RaceMap> RaceMapOf(const game::RaceScreen& race,
                                   game::RaceMode mode, const CourseMap& map,
                                   float part, const Room& room) {
    if (race.CurrentPhase() != game::RaceScreen::Phase::RACE) {
      return std::nullopt;
    }
    RaceMap shown{.place = MapPlace(mode, room), .machines = {}};
    for (int car = 0; car < game::CARS; ++car) {
      shown.machines.at(static_cast<std::size_t>(car)) =
          map.At(race.PictureOf(car, part).machine.position);
    }
    return shown;
  }

}  // namespace ace::app
