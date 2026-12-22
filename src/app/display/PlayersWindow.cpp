#include "app/display/PlayersWindow.hpp"

#include "platform/system/Device.hpp"

#include <algorithm>
#include <utility>

namespace ace::app {

  namespace {

    // The room on a screen for a window and its frame.
    SDL_Rect RoomOn(SDL_DisplayID display) {
      SDL_Rect room{};
      SDL_GetDisplayUsableBounds(display, &room);
      return room;
    }

    // The picked size in the units of a screen's windows. Windows counts in
    // the screen's pixels, which can be small.
    WindowSize PickedSizeOn(SDL_DisplayID display,
                            const game::Options& options) {
      const WindowSize size = SizeOf(options);
      const SDL_Rect room = RoomOn(display);
      const float scale = WindowScale(SDL_GetDisplayContentScale(display), size,
                                      {.width = room.w, .height = room.h});
      const auto scaled = [scale](int length) {
        return static_cast<int>(static_cast<float>(length) * scale);
      };
      return {.width = scaled(size.width), .height = scaled(size.height)};
    }

    WindowSize OpeningSize(const game::Options& options) {
      const SDL_DisplayID display = SDL_GetPrimaryDisplay();
      if (!options.ownSize) {
        return PickedSizeOn(display, options);
      }
      const SDL_Rect room = RoomOn(display);
      return FitInto(*options.ownSize, {.width = room.w, .height = room.h});
    }

#ifdef SDL_PLATFORM_MACOS
    // A window that opens in fullscreen forgets its size: macOS first makes
    // it as large as the desktop. It goes there right after instead.
    constexpr bool OPENS_FULLSCREEN = false;
#else
    constexpr bool OPENS_FULLSCREEN = true;
#endif

    SDL_WindowFlags FlagsFor(const game::Options& options) {
      if (platform::IS_PHONE || options.fullscreen) {
        return OPENS_FULLSCREEN ? SDL_WINDOW_FULLSCREEN : 0;
      }
      return options.startsMaximized ? SDL_WINDOW_MAXIMIZED : 0;
    }

    // Brings the whole frame onto the screen: a size of the player's own can
    // come from a larger one, and SDL makes room only for what is inside.
    void ShowFrame(SDL_Window* window) {
      int top = 0;
      int left = 0;
      int bottom = 0;
      int right = 0;
      const SDL_Rect room = RoomOn(SDL_GetDisplayForWindow(window));
      if (!SDL_GetWindowBordersSize(window, &top, &left, &bottom, &right) ||
          room.w <= left + right || room.h <= top + bottom) {
        return;
      }
      WindowSize size;
      SDL_GetWindowSize(window, &size.width, &size.height);
      const WindowSize fitting =
          FitInto(size, {
                            .width = room.w - left - right,
                            .height = room.h - top - bottom,
                        });
      if (fitting != size) {
        SDL_SetWindowSize(window, fitting.width, fitting.height);
      }
      int x = 0;
      int y = 0;
      SDL_GetWindowPosition(window, &x, &y);
      const int fittingX =
          std::clamp(x, room.x + left, room.x + room.w - right - fitting.width);
      const int fittingY = std::clamp(
          y, room.y + top, room.y + room.h - bottom - fitting.height);
      if (fittingX != x || fittingY != y) {
        SDL_SetWindowPosition(window, fittingX, fittingY);
      }
    }

  }  // namespace

  PlayersWindow::PlayersWindow(const render::Gpu& gpu,
                               const game::Options& options)
      : opened(OpeningSize(options)),
        window(gpu, "AceSpeeder!", opened.width, opened.height,
               FlagsFor(options)),
        scale(SDL_GetWindowDisplayScale(window.Handle())) {
    if constexpr (platform::IS_PHONE) {
      return;
    }
    if (options.fullscreen && !OPENS_FULLSCREEN) {
      SDL_SetWindowFullscreen(Handle(), true);
    } else if (!options.fullscreen && !options.startsMaximized) {
      ShowFrame(Handle());
    }
    SystemWindow& system = *this;
    control.emplace(system, options, opened);
  }

  render::GpuWindow& PlayersWindow::Get() {
    return window;
  }

  const render::GpuWindow& PlayersWindow::Get() const {
    return window;
  }

  SDL_Window* PlayersWindow::Handle() const {
    return window.Handle();
  }

  void PlayersWindow::ToggleFullscreen() {
    if (control) {
      control->ToggleFullscreen();
    }
  }

  void PlayersWindow::HandleEvent(const SDL_Event& event) {
    if (!control) {
      return;
    }
    WindowControl& noting = *control;
    switch (event.type) {
      case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
        ShowCursor(false);
        noting.NoteChange();
        break;
      case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
        ShowCursor(true);
        noting.NoteChange();
        break;
      case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED: {
        // It also comes at the start, with nothing changed.
        const float now = SDL_GetWindowDisplayScale(Handle());
        if (std::exchange(scale, now) != now) {
          noting.NoteScale();
        }
        break;
      }
      case SDL_EVENT_WINDOW_RESIZED:
      case SDL_EVENT_WINDOW_MAXIMIZED:
      case SDL_EVENT_WINDOW_RESTORED:
        noting.NoteChange();
        break;
      default:
        break;
    }
  }

  void PlayersWindow::Follow(const game::Options& options) {
    if (control) {
      control->Follow(options);
    }
  }

  std::optional<WindowControl::Change> PlayersWindow::TakeChange() {
    return control ? control->TakeChange() : std::nullopt;
  }

  std::optional<WindowControl::Change> PlayersWindow::TakeChangeNow() {
    return control ? control->TakeChangeNow() : std::nullopt;
  }

  game::Options PlayersWindow::ToKeep(const game::Options& options) const {
    return control ? control->ToKeep(options) : options;
  }

  std::uint64_t PlayersWindow::NowNs() const {
    return SDL_GetTicksNS();
  }

  bool PlayersWindow::IsFullscreen() const {
    return (SDL_GetWindowFlags(Handle()) & SDL_WINDOW_FULLSCREEN) != 0;
  }

  bool PlayersWindow::IsMaximized() const {
    return (SDL_GetWindowFlags(Handle()) & SDL_WINDOW_MAXIMIZED) != 0;
  }

  WindowSize PlayersWindow::Size() const {
    WindowSize size;
    SDL_GetWindowSize(Handle(), &size.width, &size.height);
    return size;
  }

  WindowSize PlayersWindow::PickedSize(const game::Options& options) const {
    return PickedSizeOn(SDL_GetDisplayForWindow(Handle()), options);
  }

  void PlayersWindow::SetFullscreen(bool isFullscreen) {
    SDL_SetWindowFullscreen(Handle(), isFullscreen);
  }

  void PlayersWindow::Restore() {
    SDL_RestoreWindow(Handle());
  }

  void PlayersWindow::SetSize(const WindowSize& size) {
    const auto middle = static_cast<int>(
        SDL_WINDOWPOS_CENTERED_DISPLAY(SDL_GetDisplayForWindow(Handle())));
    SDL_SetWindowSize(Handle(), size.width, size.height);
    SDL_SetWindowPosition(Handle(), middle, middle);
  }

  void PlayersWindow::ShowCursor(bool isShown) {
    if (isShown) {
      SDL_ShowCursor();
    } else {
      SDL_HideCursor();
    }
  }

}  // namespace ace::app
