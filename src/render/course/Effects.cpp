#include "render/course/Effects.hpp"

#include "game/base/Ticks.hpp"
#include "math/numbers/Trigonometry.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>

namespace ace::render {

  namespace {

    constexpr Color Grey(float value) {
      return {.red = value, .green = value, .blue = value};
    }

    // Makes the texture larger or smaller around its middle.
    void ZoomTexture(Look& look, float factor) {
      look.scaleU = factor;
      look.scaleV = factor;
      look.moveU = 0.5f * (1.0f - factor);
      look.moveV = look.moveU;
    }

    // How a machine's paint mirrors the sky (picked from pictures of races in
    // several strengths). Without a sky over it the spot of the light stays.
    Mirror PaintUnder(float skyOver) {
      return {
          .before = 0.5f * skyOver,
          .along = 1.6f * skyOver,
          .bend = 0.8f,
          .power = 20.0f,
      };
    }

  }  // namespace

  EffectFrame FrameOf(Effect effect, float progress, float ticks) {
    constexpr float GLOW = 0.6f;
    constexpr float FLAME_GLOW = 0.8f;
    EffectFrame frame{.look = {.blend = Blend::ADD, .glow = GLOW}};
    switch (effect) {
      case Effect::BACKFIRE: {
        // It flickers fast: about 3 radians a tick.
        const auto flicker = static_cast<float>(
            math::Sin(ticks * game::SCREEN_TIME_PER_TICK * 1.81818f));
        frame.scale = {.x = 24.0f, .y = 24.0f, .z = 32.0f};
        frame.move = {.y = 8.0f, .z = -18.0f};
        frame.look.glow = FLAME_GLOW;
        ZoomTexture(frame.look,
                    1.15f + 0.02f * flicker + 0.125f * (4.0f - progress));
        break;
      }
      case Effect::SPEED:
      case Effect::JUMP:
        frame.scale = {
            .x = 80.0f * progress,
            .y = -25.0f * progress,
            .z = 150.0f * progress,
        };
        frame.look.tint = Grey(1.0f - progress * progress);
        break;
      case Effect::RAMP: {
        const float wide = 25.0f + 675.0f * progress * progress;
        frame.scale = {
            .x = wide,
            .y = wide,
            .z = 10.0f + 790.0f * progress,
        };
        frame.move = {.z = 50.0f};
        frame.look.tint = Grey(1.0f - progress);
        ZoomTexture(frame.look, 1.2f - 0.5f * progress);
        break;
      }
      case Effect::RING: {
        const float left = 1.0f - progress;
        const float grown = 1.0f - left * left;
        const float wide = 800.0f * grown * grown;
        frame.scale = {.x = wide, .y = 1.0f, .z = wide};
        frame.look.tint = Grey(left);
        break;
      }
      case Effect::SEARCHLIGHT:
        frame.scale = {.x = 2000.0f, .y = 6000.0f, .z = 2000.0f};
        frame.look.tint = {.red = 0.3f, .green = 0.35f, .blue = 0.35f};
        // Its edges are soft already.
        frame.look.glow = 0.0f;
        break;
    }
    return frame;
  }

  void AddEffect(std::vector<SceneItem>& items, ModelCache& models,
                 Effect effect, const Placement& placement, float progress,
                 float ticks, const std::optional<Fog>& fog) {
    const EffectFrame frame = FrameOf(effect, progress, ticks);
    const auto* const model =
        std::ranges::find(EFFECT_MODELS, effect, &EffectModel::effect);
    const std::size_t first = items.size();
    models.Get(std::string(model->file))
        .AddTo(items,
               {
                   .position = placement.position +
                               ToWorld(frame.move, placement.orientation),
                   .orientation = placement.orientation,
                   .scale = frame.scale,
               });
    for (std::size_t i = first; i < items.size(); ++i) {
      items.at(i).look = frame.look;
      items.at(i).look.fog = fog;
    }
  }

  Placement MachineAt(Placement placement) {
    constexpr float SIZE = 18.0f;
    placement.scale = {.x = SIZE, .y = SIZE, .z = SIZE};
    return placement;
  }

  void AddMachine(std::vector<SceneItem>& items, ModelCache& models, int number,
                  const Placement& placement, float push, float ticks,
                  const std::optional<Fog>& fog, float skyOver,
                  float flameReach) {
    constexpr float FULL_FLAME = 3.5f;
    const std::size_t machine = items.size();
    models.Get(std::format("machine{}.x", number))
        .AddTo(items, MachineAt(placement), fog);
    for (std::size_t i = machine; i < items.size(); ++i) {
      items.at(i).look.mirror = PaintUnder(skyOver);
      // Not all of it: a dark machine on a dark road is hard to see.
      constexpr float SHADOWED = 0.7f;
      items.at(i).look.shadowed = SHADOWED * skyOver;
    }
    const std::size_t flame = items.size();
    AddEffect(items, models, Effect::BACKFIRE, placement, FULL_FLAME * push,
              ticks, fog);
    // It keeps its texture: the longer it is, the more of it lies one behind
    // the other.
    const float thinner = 1.0f / std::sqrt(flameReach);
    for (std::size_t i = flame; i < items.size(); ++i) {
      items.at(i).placement.scale.z *= flameReach;
      items.at(i).look.tint = {
          .red = thinner,
          .green = thinner,
          .blue = thinner,
      };
    }
  }

}  // namespace ace::render
