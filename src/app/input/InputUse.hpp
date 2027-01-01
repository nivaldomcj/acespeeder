#pragma once

#include "game/Game.hpp"
#include "game/race/Vibration.hpp"
#include "platform/input/Gamepads.hpp"
#include "platform/input/Keyboard.hpp"
#include "platform/input/Touches.hpp"

#include <optional>

// What the devices' buttons mean on the screen the game is on, and what the
// player feels there.
namespace ace::app {

  platform::Keyboard::Use KeyboardUseOf(const game::Game& game);
  platform::Touches::Use TouchUseOf(const game::Game& game);
  platform::Gamepads::Use GamepadUseOf(const game::Game& game);

  // Whether going back means something in the game now, if only a pause: if
  // not, it leads out of the game on Android.
  bool HasWayBack(const game::Game& game);

  // Whether the game stands still while another window has the focus. A race
  // doesn't: it goes into its pause, where it stays when the player comes
  // back. Nor does the way out of the game.
  bool WaitsForFocus(const game::Game& game);

  // What the last tick adds to a vibration, and how the motors run after it.
  // None where nothing is felt: only the race the player drives is, and how
  // it fails, but not its fly-by, its pause or what follows the goal, nor a
  // replay, nor anything when the settings say so.
  std::optional<game::Motors> Feel(const game::Game& game,
                                   game::Vibration& vibration);

}  // namespace ace::app
