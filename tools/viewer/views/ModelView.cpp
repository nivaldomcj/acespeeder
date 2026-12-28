#include "viewer/views/ModelView.hpp"

#include "assets/files/DataError.hpp"
#include "assets/formats/Model.hpp"
#include "assets/formats/TextureFiles.hpp"
#include "game/base/Ticks.hpp"
#include "render/course/Effects.hpp"
#include "viewer/views/CameraAngles.hpp"
#include "viewer/views/Subjects.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace ace::viewer {

  namespace {

    // As steep, and as near and as far, as one can look at a model.
    constexpr float STEEPEST = 1.5f;
    constexpr float NEAREST = 0.5f;
    constexpr float FARTHEST = 20.0f;

  }  // namespace

  ModelView::ModelView(Models& models, const Options& options,
                       const ShownLook& look, std::string_view name)
      : models(&models),
        look(look),
        files(SubjectsIn(models.Data()).models),
        ticks(options.time) {
    const auto found =
        name.empty() ? files.begin() : std::ranges::find(files, name);
    if (found == files.end()) {
      throw assets::DataError("there is no model " + std::string(name));
    }
    Load(static_cast<std::size_t>(found - files.begin()), look);
  }

  void ModelView::Load(std::size_t next, const ShownLook& nextLook) {
    const std::string& name = files.at(next);
    render::ModelCache& cache = models->With(nextLook.textures);
    const render::DrawnModel& loaded = cache.Get(name);
    std::string without;
    if (render::LookOfModel(name).texture.empty()) {
      const assets::TextureFiles known(models->Data() / "textures");
      for (const std::string& texture : known.MissingFor(cache.Read(name))) {
        without += " (without " + texture + ")";
      }
    }
    current = next;
    look = nextLook;
    model = &loaded;
    missing = std::move(without);
    effect = render::EffectModelIn(name);
  }

  const ShownLook& ModelView::Look() const {
    return look;
  }

  std::string ModelView::Subject() const {
    return files.at(current);
  }

  std::string ModelView::Title() const {
    return Subject() + missing;
  }

  void ModelView::Step(int by) {
    const auto count = static_cast<int>(files.size());
    Load(static_cast<std::size_t>((static_cast<int>(current) + by + count) %
                                  count),
         look);
    ticks = 0.0f;
  }

  void ModelView::HandleEvent(const SDL_Event& event) {
    constexpr float RADIANS_PER_PIXEL = 0.01f;
    if (event.type == SDL_EVENT_MOUSE_MOTION &&
        (event.motion.state & SDL_BUTTON_LMASK) != 0) {
      turning = false;
      turn += event.motion.xrel * RADIANS_PER_PIXEL;
      tilt = std::clamp(tilt + event.motion.yrel * RADIANS_PER_PIXEL, -STEEPEST,
                        STEEPEST);
    }
    if (event.type == SDL_EVENT_MOUSE_WHEEL) {
      distance = std::clamp(distance * (1.0f - 0.1f * event.wheel.y), NEAREST,
                            FARTHEST);
    }
    if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_SPACE) {
      turning = !turning;
    }
  }

  void ModelView::Advance(float seconds, bool /*hasKeys*/) {
    constexpr float RADIANS_PER_SECOND = 0.7f;
    if (isTimeRunning) {
      ticks += seconds * game::TICKS_PER_SECOND;
    }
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

  std::vector<ControlGroup> ModelView::MakeControls() {
    constexpr float RADIANS = std::numbers::pi_v<float> / HALF_TURN;
    std::vector<ControlGroup> groups{
        {
            .name = "Look",
            .controls =
                {
                    TexturesChoice(
                        *models, look,
                        [this](const ShownLook& next) { Load(current, next); }),
                },
        },
        {
            .name = "Camera",
            .controls =
                {
                    Switch{
                        .name = "Turn around (Space)",
                        .isOn = turning,
                        .set = [this](bool isOn) { turning = isOn; },
                    },
                    Slider{
                        .name = "Turn",
                        .value = std::remainder(turn / RADIANS, 2 * HALF_TURN),
                        .low = -HALF_TURN,
                        .high = HALF_TURN,
                        .digits = 1,
                        .set =
                            [this](float value) {
                              turn = value * RADIANS;
                              turning = false;
                            },
                    },
                    Slider{
                        .name = "Tilt",
                        .value = tilt / RADIANS,
                        .low = -STEEPEST / RADIANS,
                        .high = STEEPEST / RADIANS,
                        .digits = 1,
                        .set =
                            [this](float value) {
                              tilt = std::clamp(value * RADIANS, -STEEPEST,
                                                STEEPEST);
                            },
                    },
                    Slider{
                        .name = "Distance",
                        .value = distance,
                        .low = NEAREST,
                        .high = FARTHEST,
                        .digits = 2,
                        .set =
                            [this](float value) {
                              distance = std::clamp(value, NEAREST, FARTHEST);
                            },
                    },
                },
        },
    };
    // Nothing else of a model moves by itself.
    if (effect != nullptr) {
      groups.push_back(TimeGroup(ticks, isTimeRunning));
    }
    return groups;
  }

  std::vector<UsedTexture> ModelView::ReadTextures() {
    const std::string& name = files.at(current);
    return models->Used(look.textures,
                        TexturesOf(models->With(look.textures).Read(name),
                                   render::LookOfModel(name)));
  }

}  // namespace ace::viewer
