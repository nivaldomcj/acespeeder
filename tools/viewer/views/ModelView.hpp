#pragma once

#include "render/models/DrawnModel.hpp"
#include "render/models/EffectModel.hpp"
#include "viewer/views/Models.hpp"
#include "viewer/views/Options.hpp"
#include "viewer/views/View.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace ace::viewer {

  // Shows the game's models one at a time, turning. The effects play over
  // and over.
  class ModelView : public View {
  public:
    // Starts with this model, or with the first one if the name is empty.
    // Throws DataError when there is no such model. The models must outlive
    // it.
    ModelView(Models& models, const Options& options, const ShownLook& look,
              std::string_view name);

    [[nodiscard]] std::string Subject() const override;
    [[nodiscard]] std::string Title() const override;
    void Step(int by) override;
    void HandleEvent(const SDL_Event& event) override;
    void Advance(float seconds, bool hasKeys) override;
    [[nodiscard]] render::Scene MakeScene() override;
    [[nodiscard]] std::vector<ControlGroup> MakeControls() override;
    [[nodiscard]] const ShownLook& Look() const override;
    [[nodiscard]] std::vector<UsedTexture> ReadTextures() override;

  private:
    // Shows this one of the files in this look. When it can't be read, the view
    // stays as it was.
    void Load(std::size_t next, const ShownLook& nextLook);

    Models* models;
    ShownLook look;
    std::vector<std::string> files;
    std::size_t current = 0;
    const render::DrawnModel* model = nullptr;
    // Added to the title: the textures the game doesn't have.
    std::string missing;

    // Null when the model is no effect.
    const render::EffectModel* effect = nullptr;
    float ticks = 0.0f;
    bool isTimeRunning = true;

    float turn = 0.6f;
    float tilt = 0.35f;
    // In times the model's radius.
    float distance = 2.6f;
    bool turning = true;
  };

}  // namespace ace::viewer
