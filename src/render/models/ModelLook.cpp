#include "render/models/ModelLook.hpp"

#include "render/models/EffectModel.hpp"

#include <algorithm>
#include <array>

namespace ace::render {

  namespace {

    // Original: 0x40b8d0, for the machines and a few signs.
    constexpr Gloss MACHINE_GLOSS{
        .power = 7.5f,
        .specular = {.red = 1.8f, .green = 1.8f, .blue = 1.8f},
        .emissive = {.red = 0.25f, .green = 0.25f, .blue = 0.25f},
    };

    // Original: 0x418b18, the sign with the game's name.
    constexpr Gloss TITLE_GLOSS{
        .power = 2.0f,
        .specular = {.red = 1.2f, .green = 1.2f, .blue = 1.2f},
        .emissive = {.red = 0.5f, .green = 0.5f, .blue = 0.5f},
    };

    bool IsOneOf(std::string_view name, const auto& beginnings) {
      return std::ranges::any_of(beginnings, [&](std::string_view beginning) {
        return name.starts_with(beginning);
      });
    }

  }  // namespace

  ModelLook LookOfModel(std::string_view fileName) {
    constexpr std::array<std::string_view, 4> MACHINES{
        "machine",
        "titbar",
        "tt.",
        "nn.",
    };
    constexpr std::array<std::string_view, 3> FLAT{"door", "board", "box"};
    if (IsOneOf(fileName, MACHINES)) {
      return {
          .shading = Shading::SMOOTH,
          .hasGloss = true,
          .gloss = MACHINE_GLOSS,
      };
    }
    if (fileName.starts_with("title")) {
      return {
          .shading = Shading::SMOOTH,
          .hasGloss = true,
          .gloss = TITLE_GLOSS,
      };
    }
    if (fileName.starts_with("stage")) {
      return {.shading = Shading::SMOOTH};
    }
    if (IsOneOf(fileName, FLAT)) {
      return {.shading = Shading::FLAT};
    }
    if (const EffectModel* const effect = EffectModelIn(fileName)) {
      return {
          .blend = Blend::ADD,
          .texture = std::string(effect->texture),
          .swapsTexture = effect->swapsTexture,
      };
    }
    if (fileName.starts_with("shadow")) {
      return {.tint = {}};
    }
    // The closing sequence's.
    if (fileName.starts_with("endroll")) {
      return {.wireframe = true};
    }
    return {};
  }

  Look LookOfPart(const ModelLook& model,
                  const assets::ModelMaterial& material) {
    const Gloss own{
        .power = material.power,
        .specular = material.specular,
        .emissive = material.emissive,
    };
    return {
        .shading = model.shading,
        .blend = model.blend,
        .wireframe = model.wireframe,
        .gloss = model.hasGloss ? model.gloss : own,
        .tint = model.tint,
    };
  }

}  // namespace ace::render
