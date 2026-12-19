#include "app/App.hpp"

#include "app/GameFont.hpp"
#include "assets/CourseFile.hpp"
#include "assets/DataError.hpp"
#include "assets/Files.hpp"
#include "assets/SaveFile.hpp"
#include "platform/DataPlace.hpp"
#include "platform/SavePlace.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <utility>
#include <variant>

namespace ace::app {

  namespace {

    assets::DataFolder OpenData() {
      const std::optional<std::filesystem::path> place = platform::DataPlace();
      if (!place) {
        throw render::RenderError("finding the program's folder");
      }
      return assets::DataFolder(*place);
    }

    render::Gpu StartVideo() {
      if (!SDL_Init(SDL_INIT_VIDEO)) {
        throw render::RenderError("SDL_Init");
      }
      // Without gamepads there is still the keyboard.
      if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        SDL_Log("No gamepads: %s", SDL_GetError());
      }
      return {};
    }

    render::GpuWindow OpenWindow(const render::Gpu& gpu,
                                 const game::Options& options,
                                 bool isFullscreen) {
      struct Size {
        int width = 0;
        int height = 0;
      };
      // The original's three screen sizes.
      constexpr std::array SIZES{
          Size{.width = 320, .height = 240},
          Size{.width = 640, .height = 480},
          Size{.width = 800, .height = 600},
      };
      const Size size = SIZES.at(static_cast<std::size_t>(options.screenSize));
      return {gpu, "AceSpeeder!", size.width, size.height, isFullscreen};
    }

    // Alt and Enter, or F11. A Mac's own keys and the window's green button
    // work too.
    bool IsFullscreenKey(const SDL_Event& event) {
      if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat) {
        return false;
      }
      const bool isAlt = (event.key.mod & SDL_KMOD_ALT) != 0;
      return event.key.scancode == SDL_SCANCODE_F11 ||
             (isAlt && event.key.scancode == SDL_SCANCODE_RETURN);
    }

    std::optional<std::filesystem::path> SaveFileIn(
        const std::optional<std::filesystem::path>& folder) {
      if (!folder) {
        SDL_Log("No folder for the save and the replays: %s", SDL_GetError());
        return std::nullopt;
      }
      return *folder / "savedata.dat";
    }

    // What the player's earlier runs left, or a new save. A save that is
    // there but can't be read is left alone: file goes, and this run
    // keeps no times, ranks or options. Replays are files of their own.
    game::SaveData LoadPlayersSave(std::optional<std::filesystem::path>& file) {
      if (!file) {
        return {};
      }
      try {
        return assets::LoadSave(*file);
      } catch (const assets::DataError& error) {
        SDL_Log(
            "The save can't be read, so this run starts afresh and "
            "keeps no times or ranks: %s",
            error.what());
        file.reset();
        return {};
      }
    }

    // How many of the window's pixels make one of the original's.
    float PixelsPerUnit(const render::GpuWindow& window) {
      int width = 0;
      int height = 0;
      if (!SDL_GetWindowSizeInPixels(window.Handle(), &width, &height)) {
        return 1.0f;
      }
      const render::Area area = render::AreaOf(
          ScreenPictures::ASPECT, static_cast<std::uint32_t>(width),
          static_cast<std::uint32_t>(height));
      return static_cast<float>(area.height) / render::SCREEN_HEIGHT;
    }

    // Another number in every run.
    std::uint64_t MakeSeed() {
      SDL_Time now = 0;
      SDL_GetCurrentTime(&now);
      return static_cast<std::uint64_t>(now);
    }

  }  // namespace

  App::App()
      : data(OpenData()),
        texts(assets::GameText::Read(
            assets::ReadTextFile(data.Path() / "texts.txt"), "texts.txt")),
        saveFolder(platform::SavePlace()),
        saveFile(SaveFileIn(saveFolder)),
        replays(data.Path() / "replays", saveFolder),
        windowMode(saveFolder),
        game(MakeSeed(), replays.Find(), LoadPlayersSave(saveFile)),
        gpu(StartVideo()),
        window(
            OpenWindow(gpu, game.Saved().options, windowMode.IsFullscreen())),
        renderer(gpu, window.ColorFormat()),
        startMessage(std::in_place, gpu, data.Path(), texts) {
    SDL_Log("GPU driver: %s", SDL_GetGPUDeviceDriver(gpu.Device()));
    if (windowMode.IsFullscreen()) {
      SDL_HideCursor();
    }
  }

  SDL_AppResult App::HandleEvent(const SDL_Event& event) {
    if (IsFullscreenKey(event)) {
      const bool isFullscreen =
          (SDL_GetWindowFlags(window.Handle()) & SDL_WINDOW_FULLSCREEN) != 0;
      SDL_SetWindowFullscreen(window.Handle(), !isFullscreen);
      return SDL_APP_CONTINUE;
    }
    keyboard.HandleEvent(event);
    gamepads.HandleEvent(event);
    switch (event.type) {
      case SDL_EVENT_QUIT:
        return SDL_APP_SUCCESS;
      case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
        KeepWindowMode(true);
        break;
      case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
        KeepWindowMode(false);
        break;
      case SDL_EVENT_WILL_ENTER_BACKGROUND:
        inBackground = true;
        SetSoundPaused(true);
        break;
      case SDL_EVENT_DID_ENTER_FOREGROUND:
        // The time spent in the background is not game time.
        inBackground = false;
        RestartClock();
        break;
      default:
        break;
    }
    return SDL_APP_CONTINUE;
  }

  SDL_AppResult App::Iterate() {
    // iOS keeps calling while the app is inactive (Control Center, a call):
    // the game waits and nothing is drawn.
    if (inBackground) {
      return SDL_APP_CONTINUE;
    }
    if (IsHidden()) {
      // macOS gives a window that can't be seen about one picture a second,
      // so the game would crawl: it waits. The original runs on.
      constexpr std::uint32_t PAUSE_MS = 20;
      wasHidden = true;
      SetSoundPaused(true);
      SDL_Delay(PAUSE_MS);
      return SDL_APP_CONTINUE;
    }
    if (std::exchange(wasHidden, false)) {
      RestartClock();
    }
    if (!pictures || startMessage) {
      ShowStart();
      return SDL_APP_CONTINUE;
    }
    SetSoundPaused(false);
    sound->SetEffectsHeard(
        (SDL_GetWindowFlags(window.Handle()) & SDL_WINDOW_INPUT_FOCUS) != 0);
    const std::uint64_t now = SDL_GetTicksNS();
    const std::chrono::nanoseconds frameTime{
        static_cast<std::int64_t>(now - lastFrameNs)};
    lastFrameNs = now;
    const bool hasLoaded = runner.Advance(
        game, frameTime,
        [this] {
          const auto* const race =
              std::get_if<game::RaceScreen>(&game.CurrentScreen());
          game::ControlSet controls = keyboard.TakeControls();
          controls.Add(
              gamepads.TakeControls(race != nullptr && race->TakesBack()));
          return controls;
        },
        [this](const game::CourseNumber& number) { return LoadCourse(number); },
        [this](const game::CourseNumber& number) { return LoadReplay(number); },
        [this] { sound->Follow(game.Sounds(), game.Music()); });
    KeepReplay();
    KeepSave();
    // As the original's set-up of every race, the dressing restarts the
    // clock.
    const bool isDressed = pictures->Dress(game);
    if (hasLoaded || isDressed) {
      RestartClock();
    }
    if (std::holds_alternative<game::ExitScreen>(game.CurrentScreen())) {
      return SDL_APP_SUCCESS;
    }
    Draw(pictures->Draw(game, runner.Fraction(), PixelsPerUnit(window)));
    return SDL_APP_CONTINUE;
  }

  void App::ShowStart() {
    if (startMessage) {
      Draw(startMessage->Draw(PixelsPerUnit(window)));
    }
    const std::uint64_t now = SDL_GetTicksNS();
    if (!startedNs) {
      startedNs = now;
    }
    if (!pictures) {
      pictures = std::make_unique<ScreenPictures>(gpu, data.Path(), texts,
                                                  LoadGameFont(data.Path()));
      sound = std::make_unique<sound::SoundOutput>(data.Path());
    } else if (now - *startedNs >= StartMessage::SHOWN_FOR) {
      startMessage.reset();
      RestartClock();
    }
  }

  bool App::IsHidden() const {
    constexpr SDL_WindowFlags HIDDEN =
        SDL_WINDOW_OCCLUDED | SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN;
    return (SDL_GetWindowFlags(window.Handle()) & HIDDEN) != 0;
  }

  void App::KeepWindowMode(bool isFullscreen) {
    if (isFullscreen) {
      SDL_HideCursor();
    } else {
      SDL_ShowCursor();
    }
    try {
      windowMode.Keep(isFullscreen);
    } catch (const assets::DataError& error) {
      SDL_Log("The next start won't know about fullscreen: %s", error.what());
    }
  }

  game::Course App::LoadCourse(const game::CourseNumber& number) {
    const std::string name =
        assets::CourseFileName(number.stage, number.course);
    game::Course course =
        assets::ReadCourse(assets::ReadTextFile(data.Path() / name), name);
    pictures->Prepare(course);
    return course;
  }

  std::optional<game::Replay> App::LoadReplay(
      const game::CourseNumber& number) const {
    std::optional<game::Replay> replay =
        replays.Load(number, [](const assets::DataError& error) {
          SDL_Log("A replay can't be played: %s", error.what());
        });
    if (!replay) {
      SDL_Log("There is no replay to play on course %d-%d", number.stage + 1,
              number.course + 1);
    }
    return replay;
  }

  void App::KeepReplay() {
    if (game.KeptReplayCount() == keptReplayCount) {
      return;
    }
    keptReplayCount = game.KeptReplayCount();
    try {
      replays.Store(game.KeptReplayCourse(), game.KeptReplay());
    } catch (const assets::DataError& error) {
      SDL_Log("The replay is not kept: %s", error.what());
    }
  }

  void App::KeepSave() {
    if (game.SaveCount() == savedCount) {
      return;
    }
    savedCount = game.SaveCount();
    if (!saveFile) {
      return;
    }
    try {
      assets::StoreSave(*saveFile, game.Saved());
    } catch (const assets::DataError& error) {
      // The game goes on; the next change tries again.
      SDL_Log("%s", error.what());
    }
  }

  void App::SetSoundPaused(bool isPaused) {
    if (sound) {
      sound->SetPaused(isPaused);
    }
  }

  void App::RestartClock() {
    runner.Reset();
    lastFrameNs = SDL_GetTicksNS();
    // The start message is shown for its whole time, too.
    startedNs.reset();
  }

  void App::Draw(const render::Scene& scene) {
    try {
      renderer.DrawTo(window, scene);
    } catch (const render::RenderError& error) {
      // One picture less; the next one may do.
      SDL_Log("%s", error.what());
    }
  }

}  // namespace ace::app
