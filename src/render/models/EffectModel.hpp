#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace ace::render {

  // The models of light that the original draws with its own code and that
  // change while they last. Original: 0x425bf0.
  enum class Effect : std::uint8_t {
    // The flame behind a machine. Its progress is how hard the machine
    // pushes, from 0 to 3.5, and it doesn't end.
    BACKFIRE,
    // The others go from 0 to 1. On a boost pad, a jump and a ramp:
    SPEED,
    JUMP,
    RAMP,
    // Where a machine goes down.
    RING,
    // The beam of a searchlight; it has no progress.
    SEARCHLIGHT,
  };

  struct EffectModel {
    Effect effect = Effect::BACKFIRE;
    std::string_view file;
    // The game gives each effect this texture; the file's own doesn't count.
    std::string_view texture;
    // Whether across and down change places in the texture.
    bool swapsTexture = false;
  };

  inline constexpr std::array<EffectModel, 6> EFFECT_MODELS{
      {
          {
              .effect = Effect::BACKFIRE,
              .file = "backfire.x",
              .texture = "backfire.bmp",
              .swapsTexture = true,
          },
          {
              .effect = Effect::SPEED,
              .file = "speed.x",
              .texture = "speed.bmp",
          },
          {
              .effect = Effect::JUMP,
              .file = "jumpup.x",
              .texture = "jumpup.bmp",
          },
          {
              .effect = Effect::RAMP,
              .file = "special.x",
              .texture = "special.bmp",
              .swapsTexture = true,
          },
          {
              .effect = Effect::RING,
              .file = "ring.x",
              .texture = "ring.bmp",
          },
          {
              .effect = Effect::SEARCHLIGHT,
              .file = "search.x",
              .texture = "search.bmp",
          },
      },
  };

  // The effect this model file is for, or null.
  constexpr const EffectModel* EffectModelIn(std::string_view file) {
    for (const EffectModel& model : EFFECT_MODELS) {
      if (model.file == file) {
        return &model;
      }
    }
    return nullptr;
  }

}  // namespace ace::render
