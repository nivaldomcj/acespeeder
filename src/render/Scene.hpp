#pragma once

#include "assets/Color.hpp"
#include "math/Orientation.hpp"
#include "math/Vector3.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace ace::render {

  class Mesh;
  class Texture;

  using assets::Color;

  constexpr Color WHITE{.red = 1.0f, .green = 1.0f, .blue = 1.0f};

  // One corner of a triangle. Triangles show the side from which their
  // corners run clockwise.
  struct Vertex {
    math::Vector3 position;
    math::Vector3 normal;
    // The place in the texture, from its left and top edges.
    float u = 0.0f;
    float v = 0.0f;
    Color color = WHITE;
  };

  // The ways the original lit its meshes, each mesh in its own.
  enum class Shading : std::uint8_t {
    UNLIT,
    // One color for each triangle, the one at its first corner.
    FLAT,
    SMOOTH,
  };

  enum class Blend : std::uint8_t {
    COVER,
    // Brightens what is behind it, like a flame or a beam of light.
    ADD,
  };

  // How a lit mesh shines.
  struct Gloss {
    float power = 1.0f;
    Color specular;
    Color emissive;

    bool operator==(const Gloss&) const = default;
  };

  struct Fog {
    Color color;
    // How far ahead of the viewer it starts, and where it hides everything.
    float start = 0.0f;
    float end = 0.0f;
  };

  // Everything about how a mesh looks, except its shape and its texture.
  struct Look {
    Shading shading = Shading::UNLIT;
    Blend blend = Blend::COVER;
    bool wireframe = false;
    Gloss gloss;
    std::optional<Fog> fog;
    // Multiplies the mesh's own colors.
    Color tint = WHITE;
    // Scales and then moves the places in the texture.
    float scaleU = 1.0f;
    float scaleV = 1.0f;
    float moveU = 0.0f;
    float moveV = 0.0f;
  };

  // Where a mesh stands.
  struct Placement {
    math::Vector3 position;
    math::Orientation orientation;
    math::Vector3 scale{.x = 1.0f, .y = 1.0f, .z = 1.0f};
  };

  struct SceneItem {
    const Mesh* mesh = nullptr;
    // None for a mesh that shows only its colors.
    const Texture* texture = nullptr;
    Placement placement;
    Look look;
  };

  struct Camera {
    math::Vector3 position;
    math::Orientation orientation;
    // Half the height of what it sees, one unit ahead.
    float halfHeight = 0.75f;
    // Nothing nearer or farther is drawn.
    float near = 1.0f;
    float far = 20'000.0f;
  };

  struct Light {
    Color ambient{.red = 0.5f, .green = 0.5f, .blue = 0.5f};
    Color color{.red = 0.5f, .green = 0.5f, .blue = 0.5f};
    // The way it shines, one unit long.
    math::Vector3 direction{.z = 1.0f};
  };

  // One picture's worth: what there is, drawn in this order.
  struct Scene {
    Camera camera;
    Light light;
    Color background;
    std::vector<SceneItem> items;
  };

}  // namespace ace::render
