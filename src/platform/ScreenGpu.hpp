#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ace::platform {

  // A graphics processor, as the system tells them apart (on Windows the
  // adapter's LUID, on Linux its place among the cards).
  using GpuId = std::uint64_t;

  // What decides which graphics processor draws: the one that drives the
  // screen, and the ones SDL takes when asked for low power and when not.
  // None where the system doesn't say.
  struct GpuChoice {
    std::optional<GpuId> screens;
    std::optional<GpuId> lowPower;
    std::optional<GpuId> highPerformance;
  };

  // Whether to ask SDL for low power: only when that gives the processor
  // that drives the screen and its default doesn't. The default would draw
  // on the other one and copy every picture over, which on a laptop with
  // two takes the time of a whole picture or more.
  [[nodiscard]] bool PrefersLowPower(const GpuChoice& choice);

  // A graphics card as Linux lists it under /sys/class/drm.
  struct DrmCard {
    // Its PCI address, such as 0000:00:02.0.
    std::string pci;
    // Whether it lights a screen now, and whether one is a laptop's own.
    bool hasScreen = false;
    bool hasPanel = false;
  };

  // The choice on Linux, where SDL doesn't say which screen is the game's:
  // a laptop's own panel where one is lit (the desktops make it the main
  // screen), else the only card that lights any. SDL's Vulkan takes the
  // chip built into the processor for low power and the other by default;
  // that is the one on the PCI bus's root (00) where it is an Intel's, and
  // where neither is there, nothing is known. It can't see a desktop drawn
  // by the stronger chip while the panel is lit (X11 with NVIDIA's
  // 'performance' mode): there it takes the panel's chip all the same.
  [[nodiscard]] GpuChoice ChoiceAmong(const std::vector<DrmCard>& cards);

  // The choice for a display, as far as the system can tell: on Windows
  // from DXGI, which SDL's Direct3D 12 asks too, and only a low-power
  // adapter that can draw the game; on Linux from its cards, unless the
  // player chose a processor (DRI_PRIME, __NV_PRIME_RENDER_OFFLOAD);
  // nothing elsewhere.
  [[nodiscard]] GpuChoice GpuChoiceFor(SDL_DisplayID display);

}  // namespace ace::platform
