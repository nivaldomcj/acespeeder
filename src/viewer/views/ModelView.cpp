#include "viewer/views/ModelView.hpp"

#include "assets/files/DataError.hpp"
#include "assets/files/Files.hpp"
#include "assets/formats/Model.hpp"
#include "assets/formats/TextureFiles.hpp"
#include "game/base/Ticks.hpp"
#include "render/course/Effects.hpp"

#include <algorithm>
#include <cmath>

namespace ace::viewer {

  ModelView::ModelView(const render::Gpu& gpu, const Options& options,
                       std::string_view name)
      : gpu(&gpu),
        textures(gpu, options.data / "textures"),
        ticks(options.time) {
    for (const auto& entry :
         std::filesystem::directory_iterator(options.data / "models")) {
      // Not what a system leaves in folders, like macOS's .DS_Store.
      if (entry.path().extension() == ".x") {
        files.push_back(entry.path());
      }
    }
    std::ranges::sort(files);
    const auto found =
        std::ranges::find_if(files, [&](const std::filesystem::path& file) {
          return name.empty() || file.filename() == name;
        });
    if (found == files.end()) {
      throw assets::DataError("there is no model " + std::string(name));
    }
    current = static_cast<std::size_t>(found - files.begin());
    Load();
  }

  void ModelView::Load() {
    const std::filesystem::path& file = files.at(current);
    const std::string name = file.filename().string();
    const assets::Model read =
        assets::ReadModel(assets::ReadTextFile(file), name);
    const render::ModelLook look = render::LookOfModel(name);
    model = std::make_unique<render::DrawnModel>(*gpu, read, look, textures);
    effect = render::EffectModelIn(name);

    missing.clear();
    if (look.texture.empty()) {
      const assets::TextureFiles known(file.parent_path().parent_path() /
                                       "textures");
      for (const std::string& texture : known.MissingFor(read)) {
        missing += " (without " + texture + ")";
      }
    }
  }

  std::string ModelView::Title() const {
    return files.at(current).filename().string() + missing;
  }

  void ModelView::Step(int by) {
    const auto count = static_cast<int>(files.size());
    current = static_cast<std::size_t>(
        (static_cast<int>(current) + by + count) % count);
    ticks = 0.0f;
    Load();
  }

  void ModelView::HandleEvent(const SDL_Event& event) {
    constexpr float RADIANS_PER_PIXEL = 0.01f;
    constexpr float STEEPEST = 1.5f;
    if (event.type == SDL_EVENT_MOUSE_MOTION &&
        (event.motion.state & SDL_BUTTON_LMASK) != 0) {
      turning = false;
      turn += event.motion.xrel * RADIANS_PER_PIXEL;
      tilt = std::clamp(tilt + event.motion.yrel * RADIANS_PER_PIXEL, -STEEPEST,
                        STEEPEST);
    }
    if (event.type == SDL_EVENT_MOUSE_WHEEL) {
      distance =
          std::clamp(distance * (1.0f - 0.1f * event.wheel.y), 0.5f, 20.0f);
    }
    if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_SPACE) {
      turning = !turning;
    }
  }

  void ModelView::Advance(float seconds) {
    constexpr float RADIANS_PER_SECOND = 0.7f;
    ticks += seconds * game::TICKS_PER_SECOND;
    if (turning) {
      turn += RADIANS_PER_SECOND * seconds;
    }
  }

  render::Scene ModelView::MakeScene() {
    // An effect is shown as it changes, and the camera stands where all of
    // it fits.
    render::Placement placement;
    render::Look effectLook;
    math::Vector3 middle = model->Middle();
    float radius = model->Radius();
    if (effect != nullptr) {
      constexpr float LASTS = 45.0f;
      const float most =
          effect->effect == render::Effect::BACKFIRE ? 3.5f : 1.0f;
      const float progress = most * std::fmod(ticks, LASTS) / LASTS;
      const render::EffectFrame now =
          render::FrameOf(effect->effect, progress, ticks);
      const render::EffectFrame largest =
          render::FrameOf(effect->effect, most, ticks);
      placement.position = now.move;
      placement.scale = now.scale;
      effectLook = now.look;
      middle = {
          .x = middle.x * largest.scale.x + largest.move.x,
          .y = middle.y * largest.scale.y + largest.move.y,
          .z = middle.z * largest.scale.z + largest.move.z,
      };
      radius *= std::max({
          std::abs(largest.scale.x),
          std::abs(largest.scale.y),
          std::abs(largest.scale.z),
      });
    }

    const float far = distance * radius;
    render::Scene scene;
    scene.background = {.red = 0.25f, .green = 0.27f, .blue = 0.3f};
    scene.camera.orientation = math::AroundX(tilt) * math::AroundY(turn);
    scene.camera.position = middle - far * scene.camera.orientation.forward;
    scene.camera.halfHeight = 0.5f;
    scene.camera.near = 0.01f * radius;
    scene.camera.far = far + 2.0f * radius;
    // From behind the viewer's left shoulder.
    scene.light.direction =
        ToWorld(Normalized(math::Vector3{.x = 0.4f, .y = -0.6f, .z = 1.0f}),
                scene.camera.orientation);
    model->AddTo(scene.items, placement);
    if (effect != nullptr) {
      for (render::SceneItem& item : scene.items) {
        item.look = effectLook;
      }
    }
    return scene;
  }

}  // namespace ace::viewer
