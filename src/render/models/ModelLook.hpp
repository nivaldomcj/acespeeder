#pragma once

#include "assets/formats/Model.hpp"
#include "render/gpu/Scene.hpp"

#include <string>
#include <string_view>

namespace ace::render {

  // How the original shows one of its models. It decides this in its code;
  // the file only has the materials.
  struct ModelLook {
    Shading shading = Shading::UNLIT;
    Blend blend = Blend::COVER;
    bool wireframe = false;
    // Replaces the file's own when the game gives the model its own gloss.
    bool hasGloss = false;
    Gloss gloss;
    Color tint = WHITE;
    // Replaces the textures the file names, if not empty.
    std::string texture;
    // Whether across and down change places in the texture.
    bool swapsTexture = false;
  };

  // The look of the model in this file, as in a race or else on the screen
  // that shows it.
  ModelLook LookOfModel(std::string_view fileName);

  // The look for the part of the model that has this material.
  Look LookOfPart(const ModelLook& model,
                  const assets::ModelMaterial& material);

}  // namespace ace::render
