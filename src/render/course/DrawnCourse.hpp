#pragma once

#include "game/course/Course.hpp"
#include "game/player/SaveData.hpp"
#include "render/course/CourseMesh.hpp"
#include "render/course/Scenery.hpp"
#include "render/gpu/Renderer.hpp"
#include "render/gpu/Scene.hpp"
#include "render/models/ModelCache.hpp"

#include <optional>
#include <span>
#include <vector>

namespace ace::render {

  // A course with everything that belongs to it, ready to be drawn. The Gpu
  // and the models must outlive it.
  class DrawnCourse {
  public:
    DrawnCourse(const Gpu& gpu, const game::Course& course, ModelCache& models,
                const std::vector<Searchlight>& searchlights = {},
                std::span<const TintedStretch> tinted = {},
                const game::Detail& detail = {});

    // Makes a scene of what there is around a viewer. ticks is how long the
    // course has been shown. The camera's place and direction are the
    // caller's; the scene's are set for a race.
    // Everything is in it, however far away; the original leaves out the
    // road beyond 5,000 units and the rest beyond 9,000, and so shows things
    // all at once when one comes near.
    // sign: where the sign with the game's name stands, if not where it does
    // in a race.
    [[nodiscard]] Scene MakeScene(
        const math::Vector3& viewer, const math::Orientation& orientation,
        float ticks, const std::optional<math::Pose>& sign = {}) const;

    // The same around a viewer far from the course: the ground and the sky.
    [[nodiscard]] Scene MakeOpenGround(
        const math::Vector3& viewer,
        const math::Orientation& orientation) const;

    // Adds the searchlights, which shine over everything else.
    void AddSearchlights(Scene& scene, float ticks) const;

    // Lets the player's flame light the course around it, as bright as the
    // machine pushes hard. machine: where it stands. The original has
    // nothing like it.
    void AddFlameLight(Scene& scene, const Placement& machine,
                       float push) const;

    // The same for another machine: a soft spot of light on the road behind
    // it, which costs only its own pixels, where the player's light is worked
    // out for all of the road near it. shadow: where the machine's is, on
    // the road below it. room: how far the road goes on to its nearer side,
    // for the light must not hang in the air beside it.
    void AddFlameSpot(Scene& scene, const Placement& machine,
                      const Placement& shadow, float room) const;

    // Where a machine is drawn that the game has there. Our shadows lie on the
    // road and show how high it floats, where the original's, right under it,
    // made it look close to the road: with ours it is drawn that close. The
    // game itself knows nothing of it.
    [[nodiscard]] Placement Lowered(Placement machine) const;

    // Adds the shadows of a machine (number 1 to 8), of the kind the player has
    // picked, and is to be called before the machine itself is added. shadow:
    // where the original's lies, on the road below the machine, or none if
    // there is no road. skyOver: how much of the sky there is over it.
    void AddShadow(Scene& scene, ModelCache& models, int number,
                   const Placement& machine,
                   const std::optional<Placement>& shadow, float skyOver) const;

    // For what else there is on the course.
    [[nodiscard]] const Fog& Haze() const;

  private:
    // The shadow it throws in the light of the sky, if the player wants any.
    void AddCaster(Scene& scene, ModelCache& models, int number,
                   const Placement& machine,
                   const std::optional<Placement>& shadow, float skyOver) const;
    [[nodiscard]] Scene EmptyScene(const math::Vector3& viewer,
                                   const math::Orientation& orientation) const;
    void AddRoad(Scene& scene) const;
    void AddGroundAndSky(Scene& scene) const;
    // How much what stands under the sky takes of its shadows.
    [[nodiscard]] float Shadowed() const;

    struct Piece {
      std::optional<Mesh> textured;
      std::optional<Mesh> plain;
      bool hasLamps = false;
      bool isTunnel = false;
    };
    struct StandingGate {
      const DrawnModel* model = nullptr;
      game::Gate gate;
    };
    struct Standing {
      const DrawnModel* model = nullptr;
      Placement placement;
    };

    game::Course course;
    std::vector<Searchlight> searchlights;
    game::Detail detail;
    Mesh beam;
    Mesh spot;
    // A soft shadow's.
    Mesh square;
    const Texture* beamTexture = nullptr;
    // The original's, and the one that falls on what is lit.
    Light original;
    Light light;
    // None if the player wants the original's light, or without a sky.
    std::optional<Light> skyLight;
    // None unless something is to throw them, and still without casters.
    std::optional<ThrownShadows> shadows;
    // All that stands still and throws them, if it does.
    std::optional<Mesh> casters;
    // What the machines mirror, if they do.
    const Texture* surroundings = nullptr;
    const DrawnModel* sky = nullptr;
    const DrawnModel* ground = nullptr;
    const Texture* skyTexture = nullptr;
    // The sky divided, if there is a picture for what is above.
    std::optional<Mesh> skyAround;
    std::optional<Mesh> skyAbove;
    const Texture* aboveTexture = nullptr;
    Fog haze;
    const Texture* roadTexture = nullptr;
    std::vector<Piece> road;
    std::vector<StandingGate> gates;
    std::vector<Standing> buildings;
    std::vector<Standing> startSign;
    // One for each of the course's zones, for only those in sight are drawn.
    std::vector<Mesh> pads;
    const Texture* padTexture = nullptr;
  };

}  // namespace ace::render
