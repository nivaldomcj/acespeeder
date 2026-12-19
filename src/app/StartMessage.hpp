#pragma once

#include "assets/GameText.hpp"
#include "render/Font.hpp"
#include "render/Gpu.hpp"
#include "render/Scene.hpp"
#include "render/Text.hpp"

#include <cstdint>
#include <filesystem>
#include <string>

namespace ace::app {

  // What the window shows while the game loads: two green lines in plain
  // Arial. Original: 0x41d038, in WinMain.
  class StartMessage {
  public:
    // The original's stays as long as loading takes. Ours loads so fast
    // that it would only flash, so it stays this long, in nanoseconds.
    static constexpr std::uint64_t SHOWN_FOR = 1'000'000'000;

    // data is the game's data folder; where the system has no Arial, the
    // game's own font is used. The Gpu must outlive it.
    StartMessage(const render::Gpu& gpu, const std::filesystem::path& data,
                 const assets::GameText& texts);

    // scale: as ScreenPictures::Draw.
    [[nodiscard]] render::Scene Draw(float scale);

  private:
    render::TextWriter writer;
    std::string first;
    std::string second;
  };

}  // namespace ace::app
