#pragma once

#include "app/display/PictureFrame.hpp"
#include "app/overlay/DrawnMap.hpp"
#include "app/overlay/Overlay.hpp"
#include "app/overlay/OverlayPainter.hpp"
#include "assets/formats/GameText.hpp"
#include "game/Game.hpp"
#include "game/course/Course.hpp"
#include "game/course/CourseDressing.hpp"
#include "game/player/SaveData.hpp"
#include "render/course/DrawnCourse.hpp"
#include "render/gpu/Gpu.hpp"
#include "render/gpu/Renderer.hpp"
#include "render/gpu/Scene.hpp"
#include "render/models/ModelCache.hpp"
#include "render/models/ParticleCloud.hpp"
#include "render/text/Font.hpp"

#include <filesystem>
#include <optional>

namespace ace::app {

  // How smooth the player has the pictures.
  render::Smoothing SmoothingOf(const game::Graphics& graphics);

  // What the game's screens look like.
  class ScreenPictures {
  public:
    // data is the game's data folder. hasEnlarged: whether with the enlarged
    // textures, as the option says, whose models are ready at once. The Gpu
    // must outlive the pictures.
    ScreenPictures(const render::Gpu& gpu, const std::filesystem::path& data,
                   assets::GameText texts, render::Font font,
                   bool hasEnlarged = true);

    // Readies all that the next screens show: their course and the
    // machines.
    void Prepare(const game::Course& next);

    // Builds the course with what the race or the course demo picked for its
    // looks, when it is another race than the last, and brings the models of
    // newly chosen textures over. Returns whether it did either: that takes a
    // moment, which is not game time. Draw does it too.
    bool Dress(const game::Game& game);

    // The picture part of the way (0 to 1) from the last tick but one to the
    // last. frame: how it lies in the window.
    [[nodiscard]] render::Scene Draw(const game::Game& game, float part,
                                     const PictureFrame& frame = {});

  private:
    // With the textures the game has now.
    render::ModelCache& Models();
    void BringModels();
    void BringMachines();
    bool SetTextures(bool isEnlarged);
    [[nodiscard]] Overlay OverlayOf(const game::Game& game, float part,
                                    const PictureFrame& frame) const;
    // Without the doors.
    render::Scene DrawModels(const game::Game& game, float part);
    render::Scene DrawRace(const game::Game& game, const game::RaceScreen& race,
                           const render::DrawnCourse& around, float part);
    render::Scene DrawDemo(const game::CourseDemoScreen& demo,
                           const render::DrawnCourse& around, float part);
    // In a race, for a player who wants it.
    void AddMap(render::Scene& scene, const game::Game& game, float part,
                const PictureFrame& frame);

    const render::Gpu* gpu;
    // One for each set of textures, empty until the player has chosen it.
    render::ModelCache originals;
    render::ModelCache enlarged;
    bool hasEnlarged;
    assets::GameText texts;
    OverlayPainter painter;
    render::ParticleCloud particles;
    std::optional<game::Course> loaded;
    // The loaded course's.
    std::optional<DrawnMap> map;
    // Built from the loaded course, dressed so.
    std::optional<render::DrawnCourse> course;
    std::optional<game::CourseDressing> dressing;
    game::Detail detail;
  };

}  // namespace ace::app
