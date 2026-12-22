#pragma once

#include "app/display/WindowSize.hpp"
#include "game/player/SaveData.hpp"

#include <cstdint>
#include <optional>

namespace ace::app {

  // The system's window, as far as WindowControl needs it.
  class SystemWindow {
  public:
    SystemWindow() = default;
    virtual ~SystemWindow() = default;
    SystemWindow(const SystemWindow&) = delete;
    SystemWindow& operator=(const SystemWindow&) = delete;
    SystemWindow(SystemWindow&&) = delete;
    SystemWindow& operator=(SystemWindow&&) = delete;

    [[nodiscard]] virtual std::uint64_t NowNs() const = 0;
    [[nodiscard]] virtual bool IsFullscreen() const = 0;
    [[nodiscard]] virtual bool IsMaximized() const = 0;
    // In the window's units: on a Mac points, elsewhere pixels.
    [[nodiscard]] virtual WindowSize Size() const = 0;
    // What the size picked is on the window's screen, in the same units.
    [[nodiscard]] virtual WindowSize PickedSize(
        const game::Options& options) const = 0;

    // The system can take a moment for these, or refuse them.
    virtual void SetFullscreen(bool isFullscreen) = 0;
    virtual void Restore() = 0;
    virtual void SetSize(const WindowSize& size) = 0;

    virtual void ShowCursor(bool isShown) = 0;
  };

  // Takes a window from one state to the next, as the settings page and the
  // keys ask, and says what else has become of it. It never waits for the
  // system: each call goes on where the last one had to stop.
  class WindowControl {
  public:
    // The window must outlive it, and was opened with these options. opened:
    // the size it was opened with, which it has out of fullscreen and not
    // maximized.
    WindowControl(SystemWindow& window, const game::Options& options,
                  const WindowSize& opened);

    // Into fullscreen, or out of it.
    void ToggleFullscreen();

    // The system has done something with the window, or the player.
    void NoteChange();
    // The window's screen has another scale now, or it is on another screen.
    void NoteScale();

    // Does what the options ask for since the last time. A change can take a
    // moment, so this is called again and again.
    void Follow(const game::Options& options);

    // What has become of the window, once it has come to rest; none when the
    // options followed say the same.
    struct Change {
      bool isFullscreen = false;
      // As Options::ownSize.
      std::optional<WindowSize> ownSize;
    };
    std::optional<Change> TakeChange();
    // The same, without waiting for that.
    std::optional<Change> TakeChangeNow();

    // The options for settings.ini, where ownSize is what the next start
    // opens the window with: its size out of fullscreen and not maximized.
    // In fullscreen a picked size stays the picked one.
    [[nodiscard]] game::Options ToKeep(game::Options options) const;

  private:
    void AskFullscreen(bool isFullscreen);
    // Whether it is on its way there, or back.
    [[nodiscard]] bool IsUnderWay() const;
    // Whether the last change has taken too long to come.
    [[nodiscard]] bool IsLate() const;
    void GoOnToPickedSize();
    [[nodiscard]] std::optional<WindowSize> OwnSizeAtRest() const;

    SystemWindow* window;
    // As they are followed so far.
    game::Options followed;
    // The size it has for the one the player picked, and which one that was.
    WindowSize picked;
    WindowSize pickedFrom;
    // Its size out of fullscreen and not maximized.
    WindowSize atRest;
    // Whether it is to be in fullscreen, until it is.
    std::optional<bool> askedFullscreen;
    // Whether it is on its way to the picked size, and being restored for it.
    bool wantsPickedSize = false;
    bool isRestoring = false;
    // Whether the next size it rests at stands for the picked one, whatever
    // the system has made of it.
    bool takesSizeAsPicked = false;
    std::optional<std::uint64_t> changedNs;
  };

}  // namespace ace::app
