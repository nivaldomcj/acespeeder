#pragma once

#include "app/ScreenPictures.hpp"
#include "assets/DataFolder.hpp"
#include "assets/ReplayFolders.hpp"
#include "game/Course.hpp"
#include "game/Game.hpp"
#include "game/GameRunner.hpp"
#include "game/RaceSetup.hpp"
#include "game/Replay.hpp"
#include "platform/Keyboard.hpp"
#include "render/Gpu.hpp"
#include "render/Renderer.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace ace::app {

  // The running application: the game, its window, the GPU device that draws
  // into it, the keyboard and the clock that drives the game's ticks. SDL
  // calls it through the callbacks in Main.cpp.
  class App {
  public:
    // Opens the game's data, the window and the GPU device. Throws, with a
    // reason the player can read, when it can't.
    App();

    SDL_AppResult HandleEvent(const SDL_Event& event);

    // Runs the ticks due since the last frame, then draws one frame. Throws
    // like the constructor.
    SDL_AppResult Iterate();

  private:
    // Reads a course the game needs and readies its pictures.
    game::Course LoadCourse(const game::CourseNumber& number);
    // Reads a replay the game needs, or says in the log why it can't.
    [[nodiscard]] std::optional<game::Replay> LoadReplay(
        const game::CourseNumber& number) const;
    // Starts counting time anew, so what went by is never made up for.
    void RestartClock();
    // Writes the save when the game has changed it.
    void KeepSave();
    // Writes the race the player has just chosen to keep.
    void KeepReplay();
    void Draw();

    assets::DataFolder data;
    // The player's own folder. None when the system has none: the game goes
    // on without keeping anything.
    std::optional<std::filesystem::path> saveFolder;
    // None also when the save in it can't be read.
    std::optional<std::filesystem::path> saveFile;
    assets::ReplayFolders replays;

    // Destroyed in reverse order.
    render::Gpu gpu;
    render::GpuWindow window;
    render::Renderer renderer;
    ScreenPictures pictures;

    game::Game game;
    int savedCount = 0;
    int keptReplayCount = 0;
    platform::Keyboard keyboard;
    game::GameRunner runner;
    std::uint64_t lastFrameNs = 0;
    // What the window's title says after the game's name.
    std::string screenName;
    // Set while iOS has the app inactive or in the background: no GPU work
    // is allowed then, and that time is not game time.
    bool inBackground = false;
  };

}  // namespace ace::app
