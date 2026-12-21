#pragma once

#include "app/Overlay.hpp"
#include "app/OverlayPainter.hpp"
#include "assets/GameText.hpp"
#include "game/Course.hpp"
#include "game/CourseDressing.hpp"
#include "game/Game.hpp"
#include "render/DrawnCourse.hpp"
#include "render/Font.hpp"
#include "render/Gpu.hpp"
#include "render/ModelCache.hpp"
#include "render/ParticleCloud.hpp"
#include "render/Scene.hpp"

#include <filesystem>
#include <optional>

namespace ace::app {

  // What the game's screens look like.
  class ScreenPictures {
  public:
    // How many times wider than high the game's picture is.
    static constexpr float ASPECT =
        render::SCREEN_WIDTH / render::SCREEN_HEIGHT;

    // data is the game's data folder. The Gpu must outlive the pictures.
    ScreenPictures(const render::Gpu& gpu, const std::filesystem::path& data,
                   assets::GameText texts, render::Font font);

    // Readies all that the next screens show: their course and the
    // machines.
    void Prepare(const game::Course& next);

    // Builds the course with what the race or the course demo picked for its
    // looks, when it is another race than the last. Returns whether it did:
    // that takes a moment, which is not game time. Draw does it too.
    bool Dress(const game::Game& game);

    // The picture part of the way (0 to 1) from the last tick but one to the
    // last. scale: how many of the real screen's pixels make one of the
    // original's, for sharp words.
    [[nodiscard]] render::Scene Draw(const game::Game& game, float part,
                                     render::PixelScale scale = {});

  private:
    [[nodiscard]] Overlay OverlayOf(const game::Game& game, float part) const;
    render::Scene DrawModels(const game::Game& game, float part);
    render::Scene DrawRace(const game::Game& game, const game::RaceScreen& race,
                           const render::DrawnCourse& around, float part);
    render::Scene DrawDemo(const game::CourseDemoScreen& demo,
                           const render::DrawnCourse& around, float part);

    const render::Gpu* gpu;
    render::ModelCache models;
    assets::GameText texts;
    OverlayPainter painter;
    render::ParticleCloud particles;
    std::optional<game::Course> loaded;
    // Built from the loaded course, dressed so.
    std::optional<render::DrawnCourse> course;
    std::optional<game::CourseDressing> dressing;
  };

}  // namespace ace::app
