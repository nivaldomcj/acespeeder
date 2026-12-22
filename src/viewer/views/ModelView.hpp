#pragma once

#include "render/gpu/Gpu.hpp"
#include "render/models/DrawnModel.hpp"
#include "render/models/EffectModel.hpp"
#include "viewer/views/Options.hpp"
#include "viewer/views/View.hpp"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ace::viewer {

  // Shows the game's models one at a time, turning. The effects play over
  // and over.
  class ModelView : public View {
  public:
    // Starts with this model, or with the first one if the name is empty.
    // Throws DataError when there is no such model.
    ModelView(const render::Gpu& gpu, const Options& options,
              std::string_view name);

    [[nodiscard]] std::string Title() const override;
    void Step(int by) override;
    void HandleEvent(const SDL_Event& event) override;
    void Advance(float seconds) override;
    [[nodiscard]] render::Scene MakeScene() override;

  private:
    void Load();

    const render::Gpu* gpu;
    std::vector<std::filesystem::path> files;
    render::TextureCache textures;
    std::size_t current = 0;
    std::unique_ptr<render::DrawnModel> model;
    // Added to the title: the textures the game doesn't have.
    std::string missing;

    // Null when the model is no effect.
    const render::EffectModel* effect = nullptr;
    float ticks = 0.0f;

    float turn = 0.6f;
    float tilt = 0.35f;
    // In times the model's radius.
    float distance = 2.6f;
    bool turning = true;
  };

}  // namespace ace::viewer
