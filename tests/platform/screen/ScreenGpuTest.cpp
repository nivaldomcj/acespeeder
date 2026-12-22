#include "platform/screen/ScreenGpu.hpp"

#include <catch2/catch_test_macros.hpp>

using ace::platform::ChoiceAmong;
using ace::platform::DrmCard;
using ace::platform::GpuChoice;
using ace::platform::PrefersLowPower;

namespace {

  constexpr ace::platform::GpuId INTEL = 1;
  constexpr ace::platform::GpuId NVIDIA = 2;

}  // namespace

TEST_CASE("the low-power processor draws where it drives the screen") {
  // A laptop's own screen, wired to its Intel chip.
  CHECK(PrefersLowPower({
      .screens = INTEL,
      .lowPower = INTEL,
      .highPerformance = NVIDIA,
  }));
}

TEST_CASE("otherwise the processor SDL takes anyway draws") {
  // A screen on the NVIDIA's own port.
  CHECK_FALSE(PrefersLowPower({
      .screens = NVIDIA,
      .lowPower = INTEL,
      .highPerformance = NVIDIA,
  }));
  // One processor for everything.
  CHECK_FALSE(PrefersLowPower({
      .screens = NVIDIA,
      .lowPower = NVIDIA,
      .highPerformance = NVIDIA,
  }));
  // A screen on a third, which neither wish gives.
  CHECK_FALSE(PrefersLowPower({
      .screens = 3,
      .lowPower = INTEL,
      .highPerformance = NVIDIA,
  }));
  // Where the system doesn't say.
  CHECK_FALSE(PrefersLowPower({}));
  CHECK_FALSE(PrefersLowPower({.lowPower = INTEL, .highPerformance = NVIDIA}));
  CHECK_FALSE(PrefersLowPower({.screens = INTEL, .lowPower = INTEL}));
}

TEST_CASE("on Linux a laptop's own panel is the screen, drawn by its chip") {
  // As on a real one: Intel at 00:02.0 with the panel, NVIDIA at 01:00.0.
  const DrmCard intel{
      .pci = "0000:00:02.0",
      .hasScreen = true,
      .hasPanel = true,
  };
  DrmCard nvidia{.pci = "0000:01:00.0"};
  CHECK(PrefersLowPower(ChoiceAmong({intel, nvidia})));
  // An outside screen on the NVIDIA's port too: the panel still opens the
  // game.
  nvidia.hasScreen = true;
  CHECK(PrefersLowPower(ChoiceAmong({nvidia, intel})));
}

TEST_CASE("on Linux a screen on the strong chip alone keeps SDL's default") {
  // The lid closed, the outside screen on the NVIDIA.
  const GpuChoice closed = ChoiceAmong({
      {.pci = "0000:00:02.0"},
      {.pci = "0000:01:00.0", .hasScreen = true},
  });
  CHECK(closed.screens.has_value());
  CHECK_FALSE(PrefersLowPower(closed));
}

TEST_CASE("on Linux what can't be told apart keeps SDL's default") {
  // One chip.
  CHECK_FALSE(PrefersLowPower(ChoiceAmong({
      {.pci = "0000:00:02.0", .hasScreen = true, .hasPanel = true},
  })));
  // Two outside the PCI bus's root, as an AMD processor's own chip and
  // another: which one SDL takes for low power isn't known here.
  const GpuChoice amd = ChoiceAmong({
      {.pci = "0000:05:00.0", .hasScreen = true, .hasPanel = true},
      {.pci = "0000:01:00.0"},
  });
  CHECK_FALSE(amd.lowPower.has_value());
  CHECK_FALSE(PrefersLowPower(amd));
  // No screen lit at all, or two cards with outside screens.
  CHECK_FALSE(ChoiceAmong({{.pci = "0000:00:02.0"}, {.pci = "0000:01:00.0"}})
                  .screens.has_value());
  CHECK_FALSE(ChoiceAmong({
                              {.pci = "0000:00:02.0", .hasScreen = true},
                              {.pci = "0000:01:00.0", .hasScreen = true},
                          })
                  .screens.has_value());
  CHECK_FALSE(PrefersLowPower(ChoiceAmong({})));
}
