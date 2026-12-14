// SDL owns the main loop and calls these four functions: at start, for each
// event, for each frame and at the end. iOS needs this model; the desktops
// use it too, so every platform runs the same way.
#include "app/App.hpp"

#include <SDL3/SDL_main.h>

#include <memory>

using ace::app::App;

SDL_AppResult SDL_AppInit(void** appState, int /*argc*/, char* /*argv*/[]) {
  auto app = std::make_unique<App>();
  if (!app->Start()) {
    // Say why instead of closing silently (on a phone there is no log).
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "AceSpeeder", SDL_GetError(),
                             nullptr);
    return SDL_APP_FAILURE;
  }
  *appState = app.release();
  return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void* appState, SDL_Event* event) {
  return static_cast<App*>(appState)->HandleEvent(*event);
}

SDL_AppResult SDL_AppIterate(void* appState) {
  return static_cast<App*>(appState)->Iterate();
}

void SDL_AppQuit(void* appState, SDL_AppResult /*result*/) {
  // Takes the App back from SDL; its destructor closes everything.
  const std::unique_ptr<App> app(static_cast<App*>(appState));
}
