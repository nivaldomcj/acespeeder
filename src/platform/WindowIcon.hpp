#pragma once

#include <SDL3/SDL.h>

namespace ace::platform {

  // On Linux: gives the window the player's icon, AceSpeeder.png next to the
  // program, if it is there. Elsewhere the icon is in the program or the app.
  void ShowIcon(SDL_Window* window);

}  // namespace ace::platform
