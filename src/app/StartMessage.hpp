#pragma once

#include "app/PictureFrame.hpp"
#include "assets/GameText.hpp"
#include "render/Gpu.hpp"
#include "render/Scene.hpp"
#include "render/Text.hpp"

#include <cstdint>
#include <string>

namespace ace::app {

  // What the window shows while the game loads: two green lines, in the
  // letters of a VGA card where the original has plain Arial. Original:
  // 0x41d038, in WinMain.
  class StartMessage {
  public:
    // The original's stays as long as loading takes. Ours loads so fast
    // that it would only flash, so it stays this long, in nanoseconds,
    // while the dots of its second line come one by one.
    static constexpr std::uint64_t SHOWN_FOR = 2'000'000'000;

    // The Gpu must outlive it.
    StartMessage(const render::Gpu& gpu, const assets::GameText& texts);

    // frame: as ScreenPictures::Draw. shown: how long it has been shown,
    // in nanoseconds.
    [[nodiscard]] render::Scene Draw(const PictureFrame& frame,
                                     std::uint64_t shown);

  private:
    render::TextWriter writer;
    std::string first;
    // Without its dots.
    std::string second;
  };

}  // namespace ace::app
