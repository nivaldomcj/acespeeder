#include "app/App.hpp"

#include "assets/CourseFile.hpp"
#include "assets/Files.hpp"
#include "platform/DataPlace.hpp"

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <format>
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

    // The courses whose replay is in the data folder.
    game::CourseSet FindReplays(const std::filesystem::path& data) {
      game::CourseSet replays;
      for (int i = 0; i < game::COURSES; ++i) {
        const game::CourseNumber number = game::CourseNumber::At(i);
        const std::string name = std::format(
            "replay_{}_{}.dat", number.stage + 1, number.course + 1);
        replays.set(static_cast<std::size_t>(i),
                    std::filesystem::exists(data / "replays" / name));
      }
      return replays;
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
        gpu(StartVideo()),
        window(gpu, "AceSpeeder", WINDOW_WIDTH, WINDOW_HEIGHT),
        renderer(gpu, window.ColorFormat()),
        pictures(gpu, data.Path()),
        game(MakeSeed(), FindReplays(data.Path())) {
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
        [this](const game::CourseNumber& number) {
          return LoadCourse(number);
        });
    if (hasLoaded) {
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
    pictures.Prepare(course, game.Setup().machine);
    return course;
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
