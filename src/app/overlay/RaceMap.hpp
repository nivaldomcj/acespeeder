#pragma once

#include "app/display/Room.hpp"
#include "app/display/Strokes.hpp"
#include "app/overlay/CourseMap.hpp"
#include "game/car/Grid.hpp"
#include "game/course/RaceSetup.hpp"
#include "game/screens/RaceScreen.hpp"
#include "render/gpu/Scene.hpp"

#include <array>
#include <optional>

namespace ace::app {

  // The small map of the course in a race: ours, the original has none.
  struct RaceMap {
    // How wide and high it is, in the original's units.
    static constexpr float SIDE = 84.0f;

    render::Rectangle place;
    // Where the machines are on the map (CourseMap::At), the player's first.
    std::array<Point, game::CARS> machines;
  };

  // Where the map stands in this room, whether it shows or not.
  render::Rectangle MapPlace(game::RaceMode mode, const Room& room = {});

  // The map as it shows part of the way (0 to 1) from the last tick but one
  // to the last: at the bottom right while the race is driven, in a replay
  // above its label. In a pause it goes with the rest of the race's display.
  std::optional<RaceMap> RaceMapOf(const game::RaceScreen& race,
                                   game::RaceMode mode, const CourseMap& map,
                                   float part, const Room& room = {});

}  // namespace ace::app
