#pragma once

#include "assets/formats/Color.hpp"
#include "math/space/Vector3.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace ace::assets {

  // x points right, y up and z away from the viewer, as in the original.
  struct ModelCorner {
    math::Vector3 position;
    math::Vector3 normal;
    // The place in the texture, where 1 is its size: u from its left edge,
    // v from its bottom one (but see docs/formats.md for the effects).
    float u = 0.0f;
    float v = 0.0f;

    bool operator==(const ModelCorner&) const = default;
  };

  // Its corners run clockwise when seen from the front.
  struct ModelTriangle {
    std::array<ModelCorner, 3> corners;
    // Counts from 0 in the model's materials.
    std::size_t material = 0;

    bool operator==(const ModelTriangle&) const = default;
  };

  struct ModelMaterial {
    Color color;
    // How sharp the highlight is.
    float power = 0.0f;
    Color specular;
    Color emissive;
    // The texture's file name, empty for none. Five of the game's models
    // name one that the game doesn't have.
    std::string texture;

    bool operator==(const ModelMaterial&) const = default;
  };

  struct Model {
    std::vector<ModelMaterial> materials;
    std::vector<ModelTriangle> triangles;

    bool operator==(const Model&) const = default;
  };

  // Reads a model in DirectX's text format (docs/formats.md). Throws
  // DataError with the file's name and the line when something is wrong.
  Model ReadModel(std::string_view text, std::string_view fileName);

}  // namespace ace::assets
