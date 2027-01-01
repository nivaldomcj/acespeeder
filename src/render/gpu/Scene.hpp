#pragma once

#include "assets/formats/Color.hpp"
#include "math/space/Orientation.hpp"
#include "math/space/Vector3.hpp"

#include <cstdint>
#include <limits>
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

    bool operator==(const Vertex&) const = default;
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
    // Takes light away from what is behind it, as much of it as its own color
    // says, like a soft shadow.
    SHADE,
  };

  // How a lit mesh shines.
  struct Gloss {
    float power = 1.0f;
    Color specular;
    Color emissive;

    bool operator==(const Gloss&) const = default;
  };

  // How a lit mesh mirrors what is around it (Scene::surroundings). It only
  // gets lighter by it: what is dark leaves its own colors as they are.
  struct Mirror {
    // How much of it, looked at from straight before a surface, and from
    // along it, where more is seen.
    float before = 0.0f;
    float along = 0.0f;
    // A flat panel would mirror a single spot. So for the mirror its normal
    // leans outwards, by this many times the place in the mesh.
    float bend = 0.0f;
    // The light that shines one way is mirrored too, instead of the gloss's
    // highlight and in its color: the higher, the smaller the spot.
    float power = 1.0f;

    bool operator==(const Mirror&) const = default;
  };

  struct Fog {
    Color color;
    // How far ahead of the viewer it starts, and where it hides everything.
    float start = 0.0f;
    float end = 0.0f;
    // Counts how far away something is, also at the sides, and not only how
    // far ahead: what one turns past keeps its color.
    bool isAllAround = false;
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
    // Whether the scene's point light falls on it.
    bool catchesLight = false;
    // Whether the sky's light falls on it (Scene::skyLight), if it is unlit.
    bool isUnderSky = false;
    // Only in a scene that has surroundings, for a mesh that is lit and covers
    // what is behind it.
    std::optional<Mirror> mirror;
    // How much the scene's thrown shadows darken it where it looks towards
    // their light, from 0 to 1, if it covers what is behind it.
    float shadowed = 0.0f;
    // Whether it stands still while the viewer moves, so that a scene's rush
    // smears it (Scene::rush), if it covers what is behind it.
    bool rushesPast = false;
    // How bright a glow there is around it, 0 for none, in a scene that has
    // any.
    float glow = 0.0f;
    // Whether only those places of its texture glow whose fourth number says
    // so, each as much as that number.
    bool glowsInPlaces = false;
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

  struct Ball {
    math::Vector3 middle;
    float radius = 0.0f;
  };

  // Along the axes, from its lowest corner to its highest.
  struct Box {
    math::Vector3 low;
    math::Vector3 high;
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

  // Whether any of a ball can be in the camera's picture, which is so many
  // times wider than high.
  bool IsInSight(const Ball& ball, const Camera& camera, float aspect);

  constexpr Color GREY{.red = 0.5f, .green = 0.5f, .blue = 0.5f};

  // The original's light, as long as nothing else is said.
  struct Light {
    // What there is without a direction: from above, from all around and from
    // below. A surface gets more of the first or the last the more it looks
    // up or down. The original's is the same everywhere.
    Color above = GREY;
    Color around = GREY;
    Color below = GREY;
    // What shines one way.
    Color color = GREY;
    // That way, one unit long.
    math::Vector3 direction{.z = 1.0f};

    bool operator==(const Light&) const = default;
  };

  // Under this one everything shows its own colors.
  constexpr Light FULL_LIGHT{
      .above = WHITE,
      .around = WHITE,
      .below = WHITE,
      .color = {},
  };

  // A small light, such as a flame's, that shines to all sides. What it
  // falls on shows its own colors, only lighter.
  struct PointLight {
    math::Vector3 position;
    // How many times lighter it makes what is right beside it, less one.
    Color color;
    // Nothing farther away is lit.
    float reach = 0.0f;
  };

  // A mesh that throws a shadow, whether it shows or not.
  struct Caster {
    const Mesh* mesh = nullptr;
    Placement placement;
    // How far from its middle its shadow goes, along the light: for one that
    // stands on something which stops the light, but is no caster itself.
    float reach = std::numeric_limits<float>::max();
  };

  // The shadows that one light throws from the casters on what is behind them
  // and takes any (Look::shadowed).
  struct ThrownShadows {
    // The way the light shines, one unit long.
    math::Vector3 direction{.y = -1.0f};
    // What a color is multiplied by where all of the light is gone.
    Color left;
    // About how far from the viewer there are any. The farther, the more they
    // cost, and the softer they are far away.
    float reach = 0.0f;
    // How fine they are: the pixels along a side of the pictures that the
    // light sees (ShadowMap). Weak graphics processors pay for each.
    std::uint32_t pixels = 1024;
    std::vector<Caster> casters;
  };

  // Flat pictures are placed as on the original's screen, which is so many
  // units wide and high whatever the real one is.
  constexpr float SCREEN_WIDTH = 640.0f;
  constexpr float SCREEN_HEIGHT = 480.0f;
  constexpr float SCREEN_ASPECT = SCREEN_WIDTH / SCREEN_HEIGHT;

  // How many of the real screen's pixels make one of those units, across
  // and down. The two differ a little where the picture's area, in whole
  // pixels, isn't quite of the picture's shape.
  struct PixelScale {
    float across = 1.0f;
    float down = 1.0f;

    auto operator<=>(const PixelScale&) const = default;
  };

  struct Rectangle {
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;

    bool operator==(const Rectangle&) const = default;
  };

  // A part of a picture, flat on the screen.
  struct FlatItem {
    // None for a plain color.
    const Texture* texture = nullptr;
    // In the picture's own pixels.
    Rectangle from;
    // In the screen's units.
    Rectangle to;
    // Multiplies the picture's colors.
    Color tint = WHITE;
    Blend blend = Blend::COVER;
    // How much farther right its top is than its bottom, in units.
    float lean = 0.0f;

    bool operator==(const FlatItem&) const = default;
  };

  // One picture's worth: what there is, drawn in this order.
  struct Scene {
    Camera camera;
    // For what is lit.
    Light light;
    // For what is unlit, but under the sky (Look::isUnderSky).
    Light skyLight = FULL_LIGHT;
    std::optional<PointLight> pointLight;
    std::optional<ThrownShadows> shadows;
    // What there is all around, for what mirrors it (Look::mirror): a round
    // picture as MirroredSky makes it, or none.
    const Texture* surroundings = nullptr;
    // How far the viewer goes while the picture is taken, in the world. What
    // rushes past is smeared by it, the nearer the more. None: all is sharp.
    std::optional<math::Vector3> rush;
    // Whether there is a glow around what shines (Look::glow).
    bool hasGlow = false;
    Color background;
    std::vector<SceneItem> items;
    // Over all of those, and then what stands in front of these again.
    std::vector<FlatItem> flats;
    std::vector<SceneItem> front;
    // Whether the flat ones are over those too.
    bool areFlatsOverFront = false;
    // For what is lit there, if not the same.
    std::optional<Light> frontLight;
    // How many times wider than high the picture is. It is as large as it
    // can be and in the middle, with black around it, and has the more units
    // across the wider it is, counted from its left edge. None: it fills
    // what it is drawn into, and has the original's.
    std::optional<float> aspect;
    // Over all of that and the black, in pixels of what it is drawn into.
    std::vector<FlatItem> top;
  };

}  // namespace ace::render
