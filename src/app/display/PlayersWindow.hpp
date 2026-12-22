#pragma once

#include "app/display/WindowControl.hpp"
#include "app/display/WindowSize.hpp"
#include "game/player/SaveData.hpp"
#include "render/gpu/Gpu.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <optional>

namespace ace::app {

  // The game's window: it opens as the player last had it and does what
  // WindowControl decides. A phone's is always the whole screen, and nothing
  // changes it.
  class PlayersWindow final : private SystemWindow {
  public:
    PlayersWindow(const render::Gpu& gpu, const game::Options& options);

    [[nodiscard]] render::GpuWindow& Get();
    [[nodiscard]] const render::GpuWindow& Get() const;
    [[nodiscard]] SDL_Window* Handle() const;

    void ToggleFullscreen();
    // Notices what the player or the system does with it.
    void HandleEvent(const SDL_Event& event);

    // As WindowControl's.
    void Follow(const game::Options& options);
    std::optional<WindowControl::Change> TakeChange();
    std::optional<WindowControl::Change> TakeChangeNow();
    [[nodiscard]] game::Options ToKeep(const game::Options& options) const;

  private:
    [[nodiscard]] std::uint64_t NowNs() const override;
    [[nodiscard]] bool IsFullscreen() const override;
    [[nodiscard]] bool IsMaximized() const override;
    [[nodiscard]] WindowSize Size() const override;
    [[nodiscard]] WindowSize PickedSize(
        const game::Options& options) const override;
    void SetFullscreen(bool isFullscreen) override;
    void Restore() override;
    void SetSize(const WindowSize& size) override;
    void ShowCursor(bool isShown) override;

    // The size it was opened with.
    WindowSize opened;
    render::GpuWindow window;
    // Of the screen it is on.
    float scale;
    // None on a phone.
    std::optional<WindowControl> control;
  };

}  // namespace ace::app
