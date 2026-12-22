#pragma once

#include "game/screens/Props.hpp"
#include "math/space/Pose.hpp"
#include "math/space/Vector3.hpp"

// What the opening shows, for each moment of its clock. Original: 0x41ad50.
namespace ace::game {

  // From here on the initials stand still, and the word comes above them.
  constexpr int OPENING_LAST_PART = 1150;

  math::Pose OpeningCamera(int time);

  // Puts the models there that can be seen.
  void PlaceOpening(Props& props, int time, const math::Pose& camera);

  // The way the light shines, one unit long: it sweeps over the word.
  math::Vector3 OpeningLight(int time);

}  // namespace ace::game
