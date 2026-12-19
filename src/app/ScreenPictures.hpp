#pragma once

#include "game/Course.hpp"
#include "game/CourseDressing.hpp"
#include "game/Game.hpp"
#include "render/DrawnCourse.hpp"
#include "render/Gpu.hpp"
#include "render/ModelCache.hpp"
#include "render/Scene.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace ace::app {

  // What the game's screens look like. For now only their models; the words
  // and the flat pictures come with the game's own drawing.
  class ScreenPictures {
  public:
    // data is the game's data folder. The Gpu must outlive the pictures.
    ScreenPictures(const render::Gpu& gpu, const std::filesystem::path& data);

    // Readies all that the next screens show: their course and the
    // machines.
    void Prepare(const game::Course& next);

    // Builds the course with what the race or the course demo picked for its
    // looks, when it is another race than the last. Returns whether it did:
    // that takes a moment, which is not game time. Draw does it too.
    bool Dress(const game::Game& game);

    // The picture part of the way (0 to 1) from the last tick but one to the
    // last.
    [[nodiscard]] render::Scene Draw(const game::Game& game, float part);

  private:
    render::Scene DrawRace(const game::Game& game, const game::RaceScreen& race,
                           const render::DrawnCourse& around, float part);
    render::Scene DrawDemo(const game::CourseDemoScreen& demo,
                           const render::DrawnCourse& around, float part);

    const render::Gpu* gpu;
    render::ModelCache models;
    std::optional<game::Course> loaded;
    // Built from the loaded course, dressed so.
    std::optional<render::DrawnCourse> course;
    std::optional<game::CourseDressing> dressing;
  };

  // The name of the screen and what is chosen on it, for the window's title
  // until the screens show it themselves.
  std::string ScreenName(const game::Game& game);

}  // namespace ace::app
