#pragma once

#include "game/Game.hpp"
#include "platform/Gamepads.hpp"
#include "platform/Touches.hpp"

// What the devices' buttons mean on the screen the game is on.
namespace ace::app {

  platform::Touches::Use TouchUseOf(const game::Game& game);
  platform::Gamepads::Use GamepadUseOf(const game::Game& game);

  // Whether going back means something in the game now, if only a pause: if
  // not, it leads out of the game on Android.
  bool HasWayBack(const game::Game& game);

}  // namespace ace::app
