#pragma once

#include "app/ScreenPictures.hpp"
#include "app/display/FrameRate.hpp"
#include "app/display/PictureFrame.hpp"
#include "app/display/PlayersWindow.hpp"
#include "app/input/CounterSwitch.hpp"
#include "app/input/TouchButtons.hpp"
#include "app/overlay/CounterText.hpp"
#include "app/overlay/StartMessage.hpp"
#include "assets/files/DataFolder.hpp"
#include "assets/formats/GameText.hpp"
#include "assets/player/ReplayFolders.hpp"
#include "assets/player/SaveFiles.hpp"
#include "assets/player/SettingsFile.hpp"
#include "game/Game.hpp"
#include "game/GameRunner.hpp"
#include "game/course/Course.hpp"
#include "game/course/RaceSetup.hpp"
#include "game/race/Replay.hpp"
#include "game/race/Vibration.hpp"
#include "platform/input/Gamepads.hpp"
#include "platform/input/Keyboard.hpp"
#include "platform/input/PhoneMotor.hpp"
#include "platform/input/Touches.hpp"
#include "platform/screen/ScreenWatch.hpp"
#include "render/gpu/Gpu.hpp"
#include "render/gpu/Renderer.hpp"
#include "sound/SoundOutput.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>

namespace ace::app {

  // The running application: the game, its window, the GPU device that draws
  // into it, the keyboard, the gamepads and the clock that drives the game's
  // ticks. SDL calls it through the callbacks in Main.cpp.
  class App {
  public:
    // Opens the game's data, the window and the GPU device. Throws, with a
    // reason the player can read, when it can't.
    App();
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;
    App(App&&) = delete;
    App& operator=(App&&) = delete;

    SDL_AppResult HandleEvent(const SDL_Event& event);

    // Runs the ticks due since the last frame, then draws one frame. Throws
    // like the constructor.
    SDL_AppResult Iterate();

  private:
    // Shows the start message, loads everything behind it and, when it has
    // been there long enough, goes on to the game. Who skips the intro sees
    // black until everything is loaded, and then the game.
    void ShowStart();
    // How the game's picture lies in the window now.
    [[nodiscard]] PictureFrame Frame() const;
    // Whether the window can't be seen at all.
    [[nodiscard]] bool IsHidden() const;
    // Tells the game what has become of the window, and keeps that.
    void KeepWindow(const std::optional<WindowControl::Change>& change);
    // Reads a course the game needs and readies its pictures.
    game::Course LoadCourse(const game::CourseNumber& number);
    // Reads a replay the game needs, or says in the log why it can't.
    [[nodiscard]] std::optional<game::Replay> LoadReplay(
        const game::CourseNumber& number) const;
    // What the player holds in the next tick, on whatever device.
    game::ControlSet TakeControls();
    // On a phone: keeps the screen from going dark while the player drives
    // or watches a replay, and lets it in the menu, in a pause and in the
    // races the game shows by itself.
    void KeepAwake();
    // While the game waits, nothing sounds or vibrates.
    void SetQuiet(bool isQuiet);
    // Whether the keys and buttons go to this window: another one's player
    // hears and feels nothing.
    [[nodiscard]] bool HasFocus() const;
    // What the last tick sounds and feels like.
    void ShowTick();
    // On the device the player uses. None where nothing is felt.
    void Vibrate(const std::optional<game::Motors>& felt);
    // Starts counting time anew, so what went by is never made up for.
    void RestartClock();
    // Puts a new save in the old one's place and takes the player's replays
    // away when the player has asked for it. The settings stay.
    void DeleteSave();
    // Writes the save and the settings when the game has changed them.
    void KeepSave();
    // Writes the settings alone when a race has changed the camera's view: the
    // save stays as it is, and nothing more is written while the player drives.
    void KeepView();
    [[nodiscard]] assets::Settings SettingsNow() const;
    // Writes the settings as they are now. Whether settings.ini has them.
    bool KeepSettings();
    // Writes the race the player has just chosen to keep.
    void KeepReplay();
    // Before the clock starts for a course: what its first picture needs.
    void ReadyRenderer();
    void Draw(const render::Scene& scene);

    assets::DataFolder data;
    assets::GameText texts;
    // The player's own folder. None when the system has none: the game goes
    // on without keeping anything.
    std::optional<std::filesystem::path> saveFolder;
    assets::SaveFiles saveFiles;
    // None also when the settings in it can't be read.
    std::optional<std::filesystem::path> settingsFile;
    assets::ReplayFolders replays;
    // None before there is a settings.ini. From then on the game has the
    // options and the last race.
    std::optional<assets::Settings> settingsAtStart;
    game::Game game;
    // What settings.ini has.
    std::optional<assets::Settings> keptSettings;

    // Destroyed in reverse order.
    render::Gpu gpu;
    PlayersWindow window;
    render::Renderer renderer;
    // None once the game has started, nor for who skips the intro, and when
    // the message came.
    std::optional<StartMessage> startMessage;
    std::optional<std::uint64_t> startedNs;
    // None until everything is loaded.
    std::unique_ptr<ScreenPictures> pictures;
    std::unique_ptr<sound::SoundOutput> sound;
    TouchButtons touchButtons;

    int savedCount = 0;
    // The camera's that settings.ini has.
    int keptView;
    int deletedCount = 0;
    int keptReplayCount = 0;
    platform::Keyboard keyboard;
    platform::Gamepads gamepads;
    platform::Touches touches;
    platform::PhoneMotor phoneMotor;
    platform::ScreenWatch screenWatch;
    game::Vibration vibration;
    game::GameRunner runner;
    std::uint64_t lastFrameNs = 0;
    FrameRate frameRate;
    CounterSwitch counterSwitch;
    CounterText counterText;
    // Set while iOS has the app inactive or in the background: no GPU work
    // is allowed then, and that time is not game time.
    bool inBackground = false;
    // Set when the player leaves the window or can't see it, or comes back
    // from there or to a screen that was locked or asleep: a race is then in
    // its pause, and stays there.
    bool pausesRace = false;
    bool isAwake = true;
    // Whether the last way out of the menu was the player's choice.
    bool isPlayersRace = false;
    // Nor is the time while the window can't be seen.
    bool wasHidden = false;
  };

}  // namespace ace::app
