#include "app/App.hpp"

#include "assets/CourseFile.hpp"
#include "assets/DataError.hpp"
#include "assets/Files.hpp"
#include "assets/SaveFile.hpp"
#include "platform/DataPlace.hpp"
#include "platform/SavePlace.hpp"

#include <chrono>
#include <filesystem>
#include <optional>
#include <variant>

namespace ace::app {

  namespace {

    constexpr int WINDOW_WIDTH = 640;
    constexpr int WINDOW_HEIGHT = 480;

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
      return {};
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

    // Another number in every run.
    std::uint64_t MakeSeed() {
      SDL_Time now = 0;
      SDL_GetCurrentTime(&now);
      return static_cast<std::uint64_t>(now);
    }

  }  // namespace

  App::App()
      : data(OpenData()),
        saveFolder(platform::SavePlace()),
        saveFile(SaveFileIn(saveFolder)),
        replays(data.Path() / "replays", saveFolder),
        gpu(StartVideo()),
        window(gpu, "AceSpeeder", WINDOW_WIDTH, WINDOW_HEIGHT),
        renderer(gpu, window.ColorFormat()),
        pictures(gpu, data.Path()),
        game(MakeSeed(), replays.Find(), LoadPlayersSave(saveFile)) {
    SDL_Log("GPU driver: %s", SDL_GetGPUDeviceDriver(gpu.Device()));
    RestartClock();
  }

  SDL_AppResult App::HandleEvent(const SDL_Event& event) {
    keyboard.HandleEvent(event);
    switch (event.type) {
      case SDL_EVENT_QUIT:
        return SDL_APP_SUCCESS;
      case SDL_EVENT_WILL_ENTER_BACKGROUND:
        inBackground = true;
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
    const std::uint64_t now = SDL_GetTicksNS();
    const std::chrono::nanoseconds frameTime{
        static_cast<std::int64_t>(now - lastFrameNs)};
    lastFrameNs = now;
    // iOS keeps calling while the app is inactive (Control Center, a call):
    // the game waits and nothing is drawn.
    if (inBackground) {
      return SDL_APP_CONTINUE;
    }
    const bool hasLoaded = runner.Advance(
        game, frameTime, [this] { return keyboard.TakeControls(); },
        [this](const game::CourseNumber& number) { return LoadCourse(number); },
        [this](const game::CourseNumber& number) {
          return LoadReplay(number);
        });
    KeepReplay();
    KeepSave();
    // As the original's set-up of every race, the dressing restarts the
    // clock.
    const bool isDressed = pictures.Dress(game);
    if (hasLoaded || isDressed) {
      RestartClock();
    }
    if (std::holds_alternative<game::ExitScreen>(game.CurrentScreen())) {
      return SDL_APP_SUCCESS;
    }
    Draw();
    return SDL_APP_CONTINUE;
  }

  game::Course App::LoadCourse(const game::CourseNumber& number) {
    const std::string name =
        assets::CourseFileName(number.stage, number.course);
    game::Course course =
        assets::ReadCourse(assets::ReadTextFile(data.Path() / name), name);
    pictures.Prepare(course);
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

  void App::RestartClock() {
    runner.Reset();
    lastFrameNs = SDL_GetTicksNS();
  }

  void App::Draw() {
    const std::string name = ScreenName(game);
    if (name != screenName) {
      screenName = name;
      SDL_SetWindowTitle(window.Handle(), ("AceSpeeder - " + name).c_str());
    }
    const render::Scene scene = pictures.Draw(game, runner.Fraction());
    try {
      renderer.DrawTo(window, scene);
    } catch (const render::RenderError& error) {
      // One picture less; the next one may do.
      SDL_Log("%s", error.what());
    }
  }

}  // namespace ace::app
