#pragma once

#include "game/Course.hpp"
#include "game/Game.hpp"
#include "render/DrawnCourse.hpp"
#include "render/Gpu.hpp"
#include "render/ModelCache.hpp"
#include "render/Scene.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace ace::app {

  // What the game's screens look like. For now the course and the machine
  // where there is one, and a plain color for each other screen; the real
  // pictures come with the game's own drawing.
  class ScreenPictures {
  public:
    // data is the game's data folder. The Gpu must outlive the pictures.
    ScreenPictures(const render::Gpu& gpu, const std::filesystem::path& data);

    // Readies all that the next screens show: their course and the machine,
    // which counts from 0.
    void Prepare(const game::Course& next, int machine);

    // The picture part of the way (0 to 1) from the last tick but one to the
    // last.
    [[nodiscard]] render::Scene Draw(const game::Game& game, float part);

  private:
    const render::Gpu* gpu;
    render::ModelCache models;
    std::optional<render::DrawnCourse> course;
  };

  // The name of the screen and what is chosen on it, for the window's title
  // until the screens show it themselves.
  std::string ScreenName(const game::Game& game);

}  // namespace ace::app
