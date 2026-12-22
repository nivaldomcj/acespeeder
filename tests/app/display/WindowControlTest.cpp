#include "app/display/WindowControl.hpp"
#include "assets/player/SettingsFile.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>

using ace::app::WindowControl;
using ace::assets::ReadSettings;
using ace::assets::WriteSettings;
using ace::game::Options;
using ace::game::WindowSize;

namespace {

  constexpr WindowSize DESKTOP{.width = 2560, .height = 1018};
  constexpr WindowSize SCREEN{.width = 2560, .height = 1080};
  // The three sizes with the wide picture.
  constexpr WindowSize SMALL{.width = 427, .height = 240};
  constexpr WindowSize MIDDLE{.width = 853, .height = 480};
  constexpr WindowSize LARGE{.width = 1067, .height = 600};

  // How a system answers.
  struct System {
    std::uint64_t fullscreenMs = 700;
    bool goesFullscreen = true;
    bool leavesFullscreen = true;
    // No window is higher.
    int highest = 1000;
    float scale = 1.0f;
  };

  WindowSize Scaled(const WindowSize& size, float scale) {
    const auto scaled = [scale](int length) {
      return static_cast<int>(static_cast<float>(length) * scale);
    };
    return {.width = scaled(size.width), .height = scaled(size.height)};
  }

  // A window that does what it is asked for some time later.
  class PretendWindow final : public ace::app::SystemWindow {
  public:
    PretendWindow(const System& system, const Options& options)
        : system(system),
          normal(options.ownSize.value_or(
              Scaled(ace::app::SizeOf(options), system.scale))),
          isMaximized(options.startsMaximized && !options.fullscreen) {
      if (options.fullscreen) {
        isToBeFull = true;
        arrivesNs = system.fullscreenMs * 1'000'000;
      }
    }

    // Whether something has happened by then.
    bool Wait(std::uint64_t ms) {
      nowNs += ms * 1'000'000;
      if (restoresNs && nowNs >= *restoresNs) {
        restoresNs.reset();
        isMaximized = false;
        return true;
      }
      if (!arrivesNs || nowNs < *arrivesNs) {
        return false;
      }
      arrivesNs.reset();
      const bool isTaken =
          isToBeFull ? system.goesFullscreen : system.leavesFullscreen;
      if (isTaken) {
        isFullscreen = isToBeFull;
      }
      return isTaken;
    }

    // What the player does with the mouse.
    void Maximize(bool isWanted) {
      isMaximized = isWanted;
    }
    void Pull(const WindowSize& size) {
      normal = size;
    }
    // Onto another screen, with the size the system gives it there.
    void Rescale(float scale) {
      normal = Scaled(normal, scale / std::exchange(system.scale, scale));
    }

    // How often it was asked for fullscreen or a window, and to restore.
    [[nodiscard]] int Asked() const {
      return asked;
    }
    [[nodiscard]] int Restored() const {
      return restored;
    }
    [[nodiscard]] bool IsCursorShown() const {
      return isCursorShown;
    }

    [[nodiscard]] std::uint64_t NowNs() const override {
      return nowNs;
    }
    [[nodiscard]] bool IsFullscreen() const override {
      return isFullscreen;
    }
    [[nodiscard]] bool IsMaximized() const override {
      return isMaximized && !isFullscreen;
    }
    [[nodiscard]] WindowSize Size() const override {
      if (isFullscreen) {
        return SCREEN;
      }
      return isMaximized ? DESKTOP : normal;
    }
    [[nodiscard]] WindowSize PickedSize(const Options& options) const override {
      return Scaled(ace::app::SizeOf(options), system.scale);
    }
    void SetFullscreen(bool isWanted) override {
      ++asked;
      isToBeFull = isWanted;
      arrivesNs = nowNs + system.fullscreenMs * 1'000'000;
    }
    void Restore() override {
      ++restored;
      restoresNs = nowNs + 200'000'000;
    }
    void SetSize(const WindowSize& size) override {
      if (isFullscreen || isMaximized) {
        return;
      }
      normal = {
          .width = size.width,
          .height = std::min(size.height, system.highest),
      };
    }
    void ShowCursor(bool isWanted) override {
      isCursorShown = isWanted;
    }

  private:
    System system;
    std::uint64_t nowNs = 0;
    WindowSize normal;
    bool isFullscreen = false;
    bool isMaximized = false;
    bool isToBeFull = false;
    std::optional<std::uint64_t> arrivesNs;
    std::optional<std::uint64_t> restoresNs;
    int asked = 0;
    int restored = 0;
    bool isCursorShown = true;
  };

  // The game with its window, from one start to the end of it.
  class Session {
  public:
    explicit Session(const Options& options = {}, const System& system = {})
        : options(options),
          window(system, options),
          control(window, options,
                  options.ownSize.value_or(window.PickedSize(options))) {}

    void Run(std::uint64_t ms = 1500) {
      constexpr std::uint64_t FRAME = 16;
      for (std::uint64_t at = 0; at < ms; at += FRAME) {
        if (window.Wait(FRAME)) {
          control.NoteChange();
        }
        control.Follow(options);
        Take(control.TakeChange());
      }
    }

    void Maximize(bool isWanted) {
      window.Maximize(isWanted);
      control.NoteChange();
      Run();
    }
    void Pull(const WindowSize& size) {
      window.Pull(size);
      control.NoteChange();
      Run();
    }
    void PressF11() {
      control.ToggleFullscreen();
      Run();
    }
    // As a step on the settings page's row does.
    void StepSize() {
      if (options.fullscreen || options.ownSize) {
        options.fullscreen = false;
        options.ownSize.reset();
      } else {
        options.chosenScreenSize = (options.chosenScreenSize + 1) % 3;
      }
      Run();
    }
    void SetFullscreen(bool isWanted) {
      options.fullscreen = isWanted;
      Run();
    }

    // What settings.ini gives the next start.
    [[nodiscard]] Options AtNextStart() {
      Take(control.TakeChangeNow());
      return ReadSettings(WriteSettings({.options = control.ToKeep(options)}))
          .options;
    }

    Options options;
    PretendWindow window;
    WindowControl control;

  private:
    void Take(const std::optional<WindowControl::Change>& change) {
      if (change) {
        options.fullscreen = change->isFullscreen;
        options.ownSize = change->ownSize;
      }
    }
  };

  Options Picked(int size) {
    return {.screenSize = size, .chosenScreenSize = size};
  }

}  // namespace

TEST_CASE("a window of the picked size has none of its own") {
  Session session;
  session.Run();
  CHECK(session.options == Options{});
  session.StepSize();
  CHECK(session.window.Size() == LARGE);
  CHECK(session.options.chosenScreenSize == 2);
  CHECK(!session.options.ownSize);
  session.StepSize();
  CHECK(session.window.Size() == SMALL);
}

TEST_CASE("the player's own size is told, and a step goes back") {
  Session session(Picked(2));
  session.Pull({.width = 1000, .height = 700});
  CHECK(session.options.ownSize == WindowSize{.width = 1000, .height = 700});
  session.Maximize(true);
  CHECK(session.options.ownSize == DESKTOP);
  session.StepSize();
  CHECK(session.window.Restored() == 1);
  CHECK(session.window.Size() == LARGE);
  CHECK(session.options == Picked(2));
}

TEST_CASE("fullscreen is told once the system is there") {
  Session session;
  session.PressF11();
  CHECK(session.options.fullscreen);
  CHECK(session.options.ownSize == SCREEN);
  CHECK(!session.window.IsCursorShown());
  session.SetFullscreen(false);
  CHECK(session.window.Size() == MIDDLE);
  CHECK(session.window.IsCursorShown());
  CHECK(session.options == Options{});

  // Nothing is told on the way, nor when the player turns round on it.
  session.control.ToggleFullscreen();
  session.Run(400);
  CHECK(session.options == Options{});
  session.PressF11();
  CHECK(session.options == Options{});
  CHECK(!session.window.IsFullscreen());
}

TEST_CASE("a picked size comes out of fullscreen, asked for once") {
  Session session(Picked(2));
  session.SetFullscreen(true);
  REQUIRE(session.window.Asked() == 1);
  session.StepSize();
  CHECK(session.window.Asked() == 2);
  CHECK(session.window.Size() == LARGE);
  CHECK(session.options == Picked(2));
}

TEST_CASE("a system that refuses fullscreen isn't waited for") {
  const bool isAtStart = GENERATE(true, false);
  Options options;
  options.fullscreen = isAtStart;
  Session session(options, {.goesFullscreen = false});
  if (!isAtStart) {
    session.SetFullscreen(true);
  }
  session.Run(4000);
  CHECK(!session.options.fullscreen);
  CHECK(!session.options.ownSize);
  CHECK(session.window.IsCursorShown());
  // The settings page works on.
  session.StepSize();
  CHECK(session.window.Size() == LARGE);
}

TEST_CASE("a system that stays in fullscreen isn't asked again and again") {
  Session session({}, {.leavesFullscreen = false});
  session.SetFullscreen(true);
  session.StepSize();
  session.Run(5000);
  CHECK(session.window.Asked() == 2);
  CHECK(session.options.fullscreen);
  CHECK(session.options.ownSize == SCREEN);
}

TEST_CASE("a picked size counts as such however much of it the system gives") {
  Session session(Picked(1), {.highest = 500});
  session.StepSize();
  CHECK(session.window.Size() == WindowSize{.width = 1067, .height = 500});
  CHECK(session.options == Options{.chosenScreenSize = 2});
  // The row goes on from it.
  session.StepSize();
  CHECK(session.window.Size() == SMALL);
}

TEST_CASE("a picked size stays picked on a screen with another scale") {
  Session session({}, {.scale = 1.5f});
  session.Run();
  REQUIRE(session.window.Size() == WindowSize{.width = 1279, .height = 720});
  session.window.Rescale(1.0f);
  session.control.NoteScale();
  session.Run();
  CHECK(session.options == Options{});
  // Not one of the player's own.
  session.Pull({.width = 900, .height = 700});
  session.window.Rescale(2.0f);
  session.control.NoteScale();
  session.Run();
  CHECK(session.options.ownSize == WindowSize{.width = 1800, .height = 1400});
}

TEST_CASE("the next start has the picked size after fullscreen") {
  Session session(Picked(2));
  session.PressF11();
  Options next = session.AtNextStart();
  Options expected = Picked(2);
  expected.fullscreen = true;
  CHECK(next == expected);

  // It starts there, and is as large as before when it leaves.
  Session second(next);
  CHECK(!second.window.IsCursorShown());
  second.Run();
  CHECK(second.options.ownSize == SCREEN);
  CHECK(second.AtNextStart() == expected);
  second.PressF11();
  CHECK(second.window.Size() == LARGE);
  CHECK(second.options == Picked(2));

  // One of the player's own stays that.
  second.Pull({.width = 1000, .height = 700});
  second.PressF11();
  next = second.AtNextStart();
  CHECK(next.fullscreen);
  CHECK(next.chosenScreenSize == 2);
  CHECK(next.ownSize == WindowSize{.width = 1000, .height = 700});
}

TEST_CASE("the next start knows the size picked before it was maximized") {
  Session session(Picked(2));
  session.Maximize(true);
  const Options next = session.AtNextStart();
  CHECK(next.ownSize == LARGE);
  CHECK(next.chosenScreenSize == 2);
  // As large as the picked one, so that is what it is.
  Session second(next);
  second.Run();
  CHECK(second.options == Picked(2));

  Options maximized = Picked(2);
  maximized.startsMaximized = true;
  Session third(maximized);
  third.Run();
  CHECK(third.options.ownSize == DESKTOP);
  CHECK(third.AtNextStart().chosenScreenSize == 2);
  third.Maximize(false);
  CHECK(third.options == maximized);
}

TEST_CASE("what is picked right before the end is kept") {
  Session session(Picked(2));
  session.SetFullscreen(true);
  // Out of fullscreen, which the system is still busy with.
  session.options.fullscreen = false;
  session.options.ownSize.reset();
  session.Run(200);
  CHECK(session.window.IsFullscreen());
  CHECK(session.AtNextStart() == Picked(2));
}

TEST_CASE("a picture of another shape leaves the window as it was") {
  Session session;
  session.SetFullscreen(true);
  session.options.widePicture = false;
  session.Run();
  CHECK(session.options.fullscreen);
  // The next start and the way back have the window, not 640 x 480.
  CHECK(session.AtNextStart().ownSize == MIDDLE);
  session.SetFullscreen(false);
  CHECK(session.window.Size() == MIDDLE);
  CHECK(session.options.ownSize == MIDDLE);
  session.StepSize();
  CHECK(session.window.Size() == WindowSize{.width = 640, .height = 480});
}
