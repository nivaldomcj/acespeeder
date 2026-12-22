#include "app/App.hpp"

#include "app/InputUse.hpp"
#include "app/WindowSize.hpp"
#include "assets/CourseFile.hpp"
#include "assets/DataError.hpp"
#include "assets/Files.hpp"
#include "assets/SettingsFile.hpp"
#include "platform/DataPlace.hpp"
#include "platform/Device.hpp"
#include "platform/SavePlace.hpp"
#include "platform/ScreenGpu.hpp"
#include "platform/WindowIcon.hpp"
#include "render/TekturFont.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string_view>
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
      if constexpr (platform::IS_PHONE) {
        // The first swipe from the edge is the game's, the second iOS's.
        SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR, "2");
        // Android's way back comes as a key.
        SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
      }
      if (!SDL_Init(SDL_INIT_VIDEO)) {
        throw render::RenderError("SDL_Init");
      }
      // Without gamepads there is still the keyboard.
      if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        SDL_Log("No gamepads: %s", SDL_GetError());
      }
      // The window opens on the main screen: drawn by what drives it.
      return render::Gpu(platform::PrefersLowPower(
          platform::GpuChoiceFor(SDL_GetPrimaryDisplay())));
    }

    render::GpuWindow OpenWindow(const render::Gpu& gpu,
                                 const game::Options& options,
                                 bool isFullscreen) {
      // The original's three screen sizes.
      constexpr std::array SIZES{
          WindowSize{.width = 320, .height = 240},
          WindowSize{.width = 640, .height = 480},
          WindowSize{.width = 800, .height = 600},
      };
      const WindowSize size =
          SIZES.at(static_cast<std::size_t>(options.screenSize));
      // Windows counts in the screen's pixels, which can be small.
      const SDL_DisplayID display = SDL_GetPrimaryDisplay();
      SDL_Rect room{};
      SDL_GetDisplayUsableBounds(display, &room);
      const float scale = WindowScale(SDL_GetDisplayContentScale(display), size,
                                      {.width = room.w, .height = room.h});
      const auto scaled = [scale](int length) {
        return static_cast<int>(static_cast<float>(length) * scale);
      };
      return {gpu, "AceSpeeder!", scaled(size.width), scaled(size.height),
              isFullscreen || platform::IS_PHONE};
    }

    // Alt and Enter, or F11. A Mac's own keys and the window's green button
    // work too.
    bool IsFullscreenKey(const SDL_Event& event) {
      // A phone has nothing else.
      if (platform::IS_PHONE || event.type != SDL_EVENT_KEY_DOWN ||
          event.key.repeat) {
        return false;
      }
      const bool isAlt = (event.key.mod & SDL_KMOD_ALT) != 0;
      return event.key.scancode == SDL_SCANCODE_F11 ||
             (isAlt && event.key.scancode == SDL_SCANCODE_RETURN);
    }

    // The folder for the player's files, or none.
    std::optional<std::filesystem::path> PlayersFolder() {
      std::optional<std::filesystem::path> folder = platform::SavePlace();
      if (!folder) {
        SDL_Log("No folder for the save, the settings and the replays: %s",
                SDL_GetError());
      }
      return folder;
    }

    // A file in the player's folder; none without the folder.
    std::optional<std::filesystem::path> FileIn(
        const std::optional<std::filesystem::path>& folder,
        std::string_view name) {
      if (!folder) {
        return std::nullopt;
      }
      return *folder / name;
    }

    // Replays are files of their own.
    game::SaveData LoadPlayersSave(assets::SaveFiles& files) {
      return files.Load([](const assets::DataError& error) {
        SDL_Log(
            "A save can't be read, so this run starts afresh there and keeps "
            "no times or ranks of that game: %s",
            error.what());
      });
    }

    // What the player last set; none before there is a settings.ini.
    // Settings that are there but can't be read are left alone, as the
    // save: file goes, and this run keeps none.
    std::optional<assets::Settings> LoadPlayersSettings(
        std::optional<std::filesystem::path>& file) {
      if (!file) {
        return std::nullopt;
      }
      try {
        return assets::LoadSettings(*file);
      } catch (const assets::DataError& error) {
        SDL_Log(
            "The settings can't be read, so this run starts with the first "
            "ones and keeps none: %s",
            error.what());
        file.reset();
        return std::nullopt;
      }
    }

    // How many of the window's pixels make one of the original's.
    render::PixelScale PixelsPerUnit(const render::GpuWindow& window) {
      int width = 0;
      int height = 0;
      if (!SDL_GetWindowSizeInPixels(window.Handle(), &width, &height)) {
        return {};
      }
      return render::PixelScaleOf(render::AreaOf(
          ScreenPictures::ASPECT, static_cast<std::uint32_t>(width),
          static_cast<std::uint32_t>(height)));
    }

    // The window in points, which are as large on every screen, with what the
    // screen's edges may hide. scale: how many of its pixels make a point.
    platform::WindowShape ShapeOf(const render::GpuWindow& window,
                                  float scale) {
      int width = 0;
      int height = 0;
      SDL_GetWindowSize(window.Handle(), &width, &height);
      SDL_Rect safe{.w = width, .h = height};
      SDL_GetWindowSafeArea(window.Handle(), &safe);
#ifdef SDL_PLATFORM_IOS
      // An iPad puts its own buttons for the window in the corner, and
      // doesn't count them.
      constexpr int WINDOW_BUTTONS = 48;
#else
      constexpr int WINDOW_BUTTONS = 0;
#endif
      const float unit =
          SDL_GetWindowPixelDensity(window.Handle()) / std::max(scale, 0.1f);
      const int top =
          SDL_IsTablet() ? std::max(safe.y, WINDOW_BUTTONS) : safe.y;
      return {
          .width = unit * static_cast<float>(width),
          .height = unit * static_cast<float>(height),
          .left = unit * static_cast<float>(safe.x),
          .top = unit * static_cast<float>(top),
          .right = unit * static_cast<float>(width - safe.x - safe.w),
          .bottom = unit * static_cast<float>(height - safe.y - safe.h),
      };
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
        saveFolder(PlayersFolder()),
        saveFiles(saveFolder, data.HasRemix()),
        settingsFile(FileIn(saveFolder, "settings.ini")),
        replays(data.Path() / "replays", saveFolder),
        settingsAtStart(LoadPlayersSettings(settingsFile)),
        game(MakeSeed(), replays.Find(),
             assets::WithSettings(LoadPlayersSave(saveFiles), settingsAtStart),
             settingsAtStart.value_or(assets::Settings{}).lastRace,
             data.HasRemix() ? game::ALL_STAGES : game::STAGES),
        isFullscreen(settingsAtStart.value_or(assets::Settings{}).isFullscreen),
        gpu(StartVideo()),
        window(OpenWindow(gpu, game.Saved().options, isFullscreen)),
        renderer(gpu, window.ColorFormat()),
        startMessage(std::in_place, gpu, texts),
        touchButtons(gpu),
        touches(ScreenPictures::ASPECT, platform::IS_PHONE) {
    SDL_Log("GPU driver: %s, on %s", SDL_GetGPUDeviceDriver(gpu.Device()),
            SDL_GetStringProperty(SDL_GetGPUDeviceProperties(gpu.Device()),
                                  SDL_PROP_GPU_DEVICE_NAME_STRING, "?"));
    platform::ShowIcon(window.Handle());
    if (isFullscreen) {
      SDL_HideCursor();
    }
  }

  SDL_AppResult App::HandleEvent(const SDL_Event& event) {
    if (IsFullscreenKey(event)) {
      const bool wasFullscreen =
          (SDL_GetWindowFlags(window.Handle()) & SDL_WINDOW_FULLSCREEN) != 0;
      SDL_SetWindowFullscreen(window.Handle(), !wasFullscreen);
      return SDL_APP_CONTINUE;
    }
    if (platform::IS_PHONE && event.type == SDL_EVENT_KEY_DOWN &&
        event.key.scancode == SDL_SCANCODE_AC_BACK && !event.key.repeat &&
        !HasWayBack(game)) {
      // Out of the game, to where the phone starts its apps.
      SDL_MinimizeWindow(window.Handle());
      return SDL_APP_CONTINUE;
    }
    keyboard.HandleEvent(event);
    gamepads.HandleEvent(event);
    touches.HandleEvent(event);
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
        SetQuiet(true);
        break;
      case SDL_EVENT_DID_ENTER_FOREGROUND:
        // The time spent in the background is not game time.
        inBackground = false;
        pausesRace = true;
        RestartClock();
        break;
#ifdef SDL_PLATFORM_ANDROID
      case SDL_EVENT_WINDOW_FOCUS_LOST:
        // The notifications lie over the game, or the player is in the app
        // beside it: it runs on, but without them.
        pausesRace = true;
        break;
#endif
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
    if (screenWatch.TakeLeaving()) {
      pausesRace = true;
    }
    if (IsHidden() || screenWatch.IsLeft()) {
      // macOS gives a window that can't be seen about one picture a second,
      // so the game would crawl: it waits. The original runs on. Windows
      // would let it race on behind a locked screen.
      constexpr std::uint32_t PAUSE_MS = 20;
      wasHidden = true;
      SetQuiet(true);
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
    SetQuiet(false);
    sound->SetEffectsHeard(HasFocus());
    KeepAwake();
    const float scale = SDL_GetWindowDisplayScale(window.Handle());
    touches.SetWindow(ShapeOf(window, scale));
    const std::uint64_t now = SDL_GetTicksNS();
    const std::chrono::nanoseconds frameTime{
        static_cast<std::int64_t>(now - lastFrameNs)};
    lastFrameNs = now;
    const bool hasLoaded = runner.Advance(
        game, frameTime, [this] { return TakeControls(); },
        [this](const game::CourseNumber& number) { return LoadCourse(number); },
        [this](const game::CourseNumber& number) { return LoadReplay(number); },
        [this] { ShowTick(); });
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
    render::Scene scene =
        pictures->Draw(game, runner.Fraction(), PixelsPerUnit(window));
    touchButtons.AddTo(scene, touches, scale);
    Draw(scene);
    return SDL_APP_CONTINUE;
  }

  game::ControlSet App::TakeControls() {
    const auto* const race =
        std::get_if<game::RaceScreen>(&game.CurrentScreen());
    game::ControlSet controls = keyboard.TakeControls();
    controls.Add(gamepads.TakeControls(GamepadUseOf(game)));
    controls.Add(touches.TakeControls(TouchUseOf(game)));
    const bool isRacing = race != nullptr &&
                          race->CurrentPhase() == game::RaceScreen::Phase::RACE;
    if (std::exchange(pausesRace, false) && isRacing) {
      controls.Add(game::Control::BACK);
    }
    return controls;
  }

  void App::KeepAwake() {
    if constexpr (platform::IS_PHONE) {
      if (const auto* const menu =
              std::get_if<game::MenuScreen>(&game.CurrentScreen())) {
        isPlayersRace = menu->CurrentPage() == game::MenuScreen::Page::TO_RACE;
      }
      const auto* const race =
          std::get_if<game::RaceScreen>(&game.CurrentScreen());
      const bool isDriven =
          race != nullptr && isPlayersRace &&
          race->CurrentPhase() != game::RaceScreen::Phase::PAUSE;
      if (isDriven == isAwake) {
        return;
      }
      isAwake = isDriven;
      if (isDriven) {
        SDL_DisableScreenSaver();
      } else {
        SDL_EnableScreenSaver();
      }
    }
  }

  void App::ShowStart() {
    if (!pictures) {
      // The message's first picture, then the load, which draws nothing:
      // its time counts from the picture after, so that a slow load skips
      // none of its dots.
      if (startMessage) {
        Draw(startMessage->Draw(PixelsPerUnit(window), 0));
      }
      pictures = std::make_unique<ScreenPictures>(gpu, data.Path(), texts,
                                                  render::LoadTekturFont());
      sound = std::make_unique<sound::SoundOutput>(data.Path());
      return;
    }
    const std::uint64_t now = SDL_GetTicksNS();
    const std::uint64_t started = startedNs.value_or(now);
    startedNs = started;
    if (startMessage) {
      Draw(startMessage->Draw(PixelsPerUnit(window), now - started));
    }
    if (now - started >= StartMessage::SHOWN_FOR) {
      startMessage.reset();
      RestartClock();
    }
  }

  bool App::IsHidden() const {
    constexpr SDL_WindowFlags HIDDEN =
        SDL_WINDOW_OCCLUDED | SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN;
    return (SDL_GetWindowFlags(window.Handle()) & HIDDEN) != 0;
  }

  void App::KeepWindowMode(bool newFullscreen) {
    if constexpr (platform::IS_PHONE) {
      // There is nothing to choose.
      return;
    }
    if (newFullscreen) {
      SDL_HideCursor();
    } else {
      SDL_ShowCursor();
    }
    if (newFullscreen != isFullscreen) {
      isFullscreen = newFullscreen;
      KeepSettings();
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
    // Until settings.ini keeps the options, the save keeps them too, as the
    // original's and older versions' did.
    const bool hasSettings = KeepSettings();
    saveFiles.Store(
        game.Saved(),
        hasSettings ? assets::SaveLayout::PROGRESS : assets::SaveLayout::WHOLE,
        [](const assets::DataError& error) {
          // The game goes on; the next change tries again.
          SDL_Log("%s", error.what());
        });
  }

  bool App::KeepSettings() {
    if (!settingsFile) {
      return false;
    }
    try {
      assets::StoreSettings(*settingsFile, {
                                               .options = game.Saved().options,
                                               .isFullscreen = isFullscreen,
                                               .lastRace = game.Picked(),
                                           });
      return true;
    } catch (const assets::DataError& error) {
      // The game goes on; the next change tries again.
      SDL_Log("%s", error.what());
      return false;
    }
  }

  void App::SetQuiet(bool isQuiet) {
    if (sound) {
      sound->SetPaused(isQuiet);
    }
    if (isQuiet) {
      Vibrate(std::nullopt);
    }
  }

  bool App::HasFocus() const {
    return (SDL_GetWindowFlags(window.Handle()) & SDL_WINDOW_INPUT_FOCUS) != 0;
  }

  void App::ShowTick() {
    sound->Follow(game.Sounds(), game.Music());
    const std::optional<game::Motors> felt = Feel(game, vibration);
    Vibrate(HasFocus() ? felt : std::nullopt);
  }

  void App::Vibrate(const std::optional<game::Motors>& felt) {
    gamepads.Vibrate(felt.value_or(game::Motors{}));
    phoneMotor.Vibrate(touches.IsInUse() ? felt : std::nullopt);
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
