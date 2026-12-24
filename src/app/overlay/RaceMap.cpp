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
    // Where it has to go up, it stays clear of the pause's choices, over which
    // it keeps its place.
    constexpr render::Rectangle CHOICES{
        .left = 100.0f,
        .top = 226.0f,
        .right = 515.0f,
        .bottom = 256.0f,
    };
    return room.Without(CHOICES).AtRight({
        .left = RIGHT - RaceMap::SIDE,
        .top = bottom - RaceMap::SIDE,
        .right = RIGHT,
        .bottom = bottom,
    });
  }

  std::optional<RaceMap> RaceMapOf(const game::RaceScreen& race,
                                   game::RaceMode mode, const CourseMap& map,
                                   float part, const Room& room) {
    using Phase = game::RaceScreen::Phase;
    if (race.CurrentPhase() != Phase::RACE &&
        race.CurrentPhase() != Phase::PAUSE) {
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
