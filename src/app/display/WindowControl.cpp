#include "app/display/WindowControl.hpp"

#include <utility>

namespace ace::app {

  WindowControl::WindowControl(SystemWindow& window,
                               const game::Options& options,
                               const WindowSize& opened)
      : window(&window),
        followed(options),
        picked(window.PickedSize(options)),
        pickedFrom(SizeOf(options)),
        atRest(opened),
        // Looked at once it rests: the system may have refused something.
        changedNs(window.NowNs()) {
    if (options.fullscreen) {
      askedFullscreen = true;
      window.ShowCursor(false);
    } else if (!options.startsMaximized) {
      atRest = window.Size();
    }
    if (!options.ownSize) {
      picked = atRest;
    }
  }

  void WindowControl::AskFullscreen(bool isFullscreen) {
    window->SetFullscreen(isFullscreen);
    askedFullscreen = isFullscreen;
    changedNs = window->NowNs();
  }

  bool WindowControl::IsUnderWay() const {
    return askedFullscreen && *askedFullscreen != window->IsFullscreen();
  }

  bool WindowControl::IsLate() const {
    // macOS takes 0.7 s to fullscreen. A system that never goes there isn't
    // waited for.
    constexpr std::uint64_t LONGEST = 3'000'000'000;
    return changedNs && window->NowNs() - *changedNs > LONGEST;
  }

  void WindowControl::ToggleFullscreen() {
    wantsPickedSize = false;
    // Back, when it is still on its way.
    AskFullscreen(!window->IsFullscreen() != IsUnderWay());
  }

  void WindowControl::NoteChange() {
    changedNs = window->NowNs();
  }

  void WindowControl::NoteScale() {
    // The system makes the window larger or smaller with the scale.
    takesSizeAsPicked = takesSizeAsPicked || !followed.ownSize;
    NoteChange();
  }

  void WindowControl::Follow(const game::Options& options) {
    const WindowChange change =
        ChangeBetween(std::exchange(followed, options), options);
    switch (change) {
      case WindowChange::NONE:
        break;
      case WindowChange::FULLSCREEN:
      case WindowChange::WINDOW:
        wantsPickedSize = false;
        AskFullscreen(change == WindowChange::FULLSCREEN);
        break;
      case WindowChange::PICKED_SIZE:
        wantsPickedSize = true;
        isRestoring = false;
        NoteChange();
        break;
    }
    GoOnToPickedSize();
  }

  // One step each time, when the one before has arrived: a window that fills
  // the screen takes no size.
  void WindowControl::GoOnToPickedSize() {
    if (!wantsPickedSize || (IsUnderWay() && !IsLate())) {
      return;
    }
    if (window->IsFullscreen() && !IsLate()) {
      AskFullscreen(false);
      return;
    }
    if (window->IsMaximized() && !IsLate()) {
      if (!std::exchange(isRestoring, true)) {
        window->Restore();
      }
      return;
    }
    wantsPickedSize = false;
    picked = window->PickedSize(followed);
    pickedFrom = SizeOf(followed);
    takesSizeAsPicked = true;
    window->SetSize(picked);
    NoteChange();
  }

  std::optional<WindowControl::Change> WindowControl::TakeChange() {
    // Longer than the system takes from one step of a change to the next.
    constexpr std::uint64_t REST = 250'000'000;
    if (!changedNs || window->NowNs() - *changedNs < REST || wantsPickedSize ||
        (IsUnderWay() && !IsLate())) {
      return std::nullopt;
    }
    askedFullscreen.reset();
    return TakeChangeNow();
  }

  std::optional<WindowControl::Change> WindowControl::TakeChangeNow() {
    if (wantsPickedSize || !std::exchange(changedNs, std::nullopt)) {
      return std::nullopt;
    }
    const bool isFullscreen = askedFullscreen.value_or(window->IsFullscreen());
    const bool isFilling = isFullscreen || window->IsMaximized();
    if (!isFilling && !IsUnderWay()) {
      atRest = window->Size();
      if (std::exchange(takesSizeAsPicked, false)) {
        picked = atRest;
      }
    }
    window->ShowCursor(!isFullscreen);
    const Change change{
        .isFullscreen = isFullscreen,
        .ownSize = isFilling ? std::optional(window->Size()) : OwnSizeAtRest(),
    };
    if (change.isFullscreen == followed.fullscreen &&
        change.ownSize == followed.ownSize) {
      return std::nullopt;
    }
    followed.fullscreen = change.isFullscreen;
    followed.ownSize = change.ownSize;
    return change;
  }

  std::optional<WindowSize> WindowControl::OwnSizeAtRest() const {
    // While it filled the screen the picture may have got another shape,
    // which the size picked before doesn't have.
    const bool isOther = SizeOf(followed) != pickedFrom;
    return isOther || atRest != picked ? std::optional(atRest) : std::nullopt;
  }

  game::Options WindowControl::ToKeep(game::Options options) const {
    if (options.ownSize) {
      options.ownSize = options.fullscreen ? OwnSizeAtRest() : atRest;
    }
    return options;
  }

}  // namespace ace::app
