#include "render/course/DrawnCourse.hpp"

#include "render/course/CourseMesh.hpp"
#include "render/course/Effects.hpp"
#include "render/course/Scenery.hpp"

#include <cmath>
#include <format>
#include <utility>

namespace ace::render {

  namespace {

    std::optional<Mesh> MeshOf(const Gpu& gpu,
                               const std::vector<Vertex>& corners) {
      if (corners.empty()) {
        return std::nullopt;
      }
      return Mesh(gpu, corners);
    }

    // Gates, buildings and searchlights show up to this distance.
    constexpr float SCENERY_SIGHT = 9000.0f;

    // The ground is a square that moves with the viewer in steps as wide as
    // its texture, so it never seems to move. Original: 0x413357.
    Placement GroundAround(const math::Vector3& viewer) {
      constexpr float STEP = 8000.0f;
      constexpr float SIZE = 32'000.0f;
      return {
          .position =
              {
                  .x = std::floor(viewer.x / STEP) * STEP,
                  .z = std::floor(viewer.z / STEP) * STEP,
              },
          .scale = {.x = SIZE, .y = SIZE, .z = SIZE},
      };
    }

    // The sky moves with the viewer too, but stays on the ground.
    Placement SkyAround(const math::Vector3& viewer) {
      return {
          .position = {.x = viewer.x, .z = viewer.z},
          .scale = {.x = 16'200.0f, .y = 10'125.0f, .z = 16'200.0f},
      };
    }

    // Behind everything when the sky isn't drawn. Original: null_blu.bmp.
    constexpr Color NO_SKY{.red = 15.0f / 255.0f, .blue = 31.0f / 255.0f};

  }  // namespace

  DrawnCourse::DrawnCourse(const Gpu& gpu, const game::Course& course,
                           ModelCache& models,
                           std::vector<Searchlight> searchlights,
                           std::span<const TintedStretch> tinted,
                           const game::Detail& detail)
      : models(&models),
        course(course),
        searchlights(std::move(searchlights)),
        detail(detail),
        padTexture(models.Textures().Find("jboard.bmp")) {
    const int set = course.scenerySet + 1;
    sky = &models.Get(std::format("sky{}.x", set));
    ground = &models.Get(std::format("ground{}.x", set));
    roadTexture = models.Textures().Find(std::format("course{}.bmp", set));
    light.direction = CourseLight(course).forward;

    for (const RoadPiece& piece : BuildRoad(course, tinted)) {
      road.push_back({
          .textured = MeshOf(gpu, piece.textured),
          .plain = MeshOf(gpu, piece.plain),
          .reach = piece.reach,
      });
    }
    for (const game::Gate& gate : course.gates) {
      if (!detail.objects) {
        break;
      }
      gates.push_back({
          .model = &models.Get(std::format("gate{}.x", gate.model + 1)),
          .gate = gate,
      });
    }
    for (const game::Building& building : course.buildings) {
      if (!detail.objects) {
        break;
      }
      buildings.push_back({
          .model = &models.Get(std::format("build{}.x", building.model + 1)),
          .placement = PlaceBuilding(course, building),
      });
    }
    // The name first.
    startSign = {
        {.model = &models.Get("title.x"), .placement = PlaceStartSign(course)},
        {.model = &models.Get("titbar.x"), .placement = PlaceStartBar(course)},
    };
    pads = MeshOf(gpu, BuildPads(course));
  }

  Scene DrawnCourse::MakeScene(const math::Vector3& viewer,
                               const math::Orientation& orientation,
                               float ticks,
                               const std::optional<math::Pose>& sign) const {
    constexpr float SIGN_SIGHT = 5000.0f;
    const auto within = [&](const Placement& placement, float sight) {
      return Length(placement.position - viewer) < sight;
    };

    Scene scene = MakeOpenGround(viewer, orientation);
    for (const Standing& standing : startSign) {
      Placement placement = standing.placement;
      if (sign && &standing == &startSign.front()) {
        placement.position = sign->position;
        placement.orientation = sign->orientation;
      }
      if (within(placement, SIGN_SIGHT)) {
        standing.model->AddTo(scene.items, placement);
      }
    }
    for (const Piece& piece : road) {
      if (!InSight(piece.reach, viewer)) {
        continue;
      }
      const Look look{.fog = RaceFog()};
      if (piece.textured) {
        scene.items.push_back({
            .mesh = &*piece.textured,
            .texture = roadTexture,
            .look = look,
        });
      }
      if (piece.plain) {
        scene.items.push_back({.mesh = &*piece.plain, .look = look});
      }
    }
    for (const StandingGate& gate : gates) {
      const Placement placement = PlaceGate(course, gate.gate, ticks);
      if (within(placement, SCENERY_SIGHT)) {
        gate.model->AddTo(scene.items, placement, RaceFog());
      }
    }
    for (const Standing& building : buildings) {
      if (within(building.placement, SCENERY_SIGHT)) {
        building.model->AddTo(scene.items, building.placement, RaceFog());
      }
    }
    if (pads) {
      Look look = PadLook(ticks);
      look.fog = RaceFog();
      scene.items.push_back(
          {.mesh = &*pads, .texture = padTexture, .look = look});
    }
    return scene;
  }

  Scene DrawnCourse::MakeOpenGround(
      const math::Vector3& viewer, const math::Orientation& orientation) const {
    Scene scene{
        .camera = {.position = viewer, .orientation = orientation},
        .light = light,
    };
    ground->AddTo(scene.items, GroundAround(viewer));
    if (detail.sky) {
      sky->AddTo(scene.items, SkyAround(viewer));
    } else {
      scene.background = NO_SKY;
    }
    return scene;
  }

  void DrawnCourse::AddSearchlights(Scene& scene, float ticks) const {
    if (!detail.lights) {
      return;
    }
    for (const Searchlight& searchlight : searchlights) {
      const Placement placement = PlaceSearchlight(course, searchlight, ticks);
      if (Length(placement.position - scene.camera.position) < SCENERY_SIGHT) {
        AddEffect(scene.items, *models, Effect::SEARCHLIGHT, placement, 0.0f,
                  ticks, RaceFog());
      }
    }
  }

}  // namespace ace::render
