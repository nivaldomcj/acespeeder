#include "render/course/DrawnCourse.hpp"

#include "render/course/CourseMesh.hpp"
#include "render/course/Effects.hpp"
#include "render/course/Horizon.hpp"
#include "render/course/RoadSheet.hpp"
#include "render/course/Scenery.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <string>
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

    // The original's ground and sky, this many times as large, so that the
    // largest course lies between them.
    constexpr float LARGER = 4.0f;
    // To the top of the sky and a little farther.
    constexpr float FARTHEST = 80'000.0f;

    // The ground is a square that moves with the viewer in steps as wide as
    // its texture, so it never seems to move. Original: 0x413357.
    Placement GroundAround(const math::Vector3& viewer) {
      constexpr float STEP = 8000.0f;
      constexpr float SIZE = LARGER * 32'000.0f;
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
          .scale =
              LARGER *
              math::Vector3{.x = 16'200.0f, .y = 10'125.0f, .z = 16'200.0f},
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
        padTexture(models.Textures().Find("jboard.bmp", nullptr,
                                          Texture::Sizes::OF_SHEET)) {
    const int set = course.scenerySet + 1;
    sky = &models.Get(std::format("sky{}.x", set));
    ground = &models.Get(std::format("ground{}.x", set));
    const std::string skyName = std::format("sky{}.bmp", set);
    skyTexture = models.Textures().Find(skyName, HazySky);
    const auto picture = models.Textures().Read(skyName);
    haze = RaceHaze(detail.sky && picture ? HorizonOf(*picture) : NO_SKY);
    roadTexture =
        models.Textures().Find(std::format("course{}.bmp", set), RoadSheet);
    light.direction = CourseLight(course).forward;

    for (RoadPiece& piece : BuildRoad(course, tinted)) {
      std::ranges::for_each(piece.textured, MoveToRoadSheet);
      road.push_back({
          .textured = MeshOf(gpu, piece.textured),
          .plain = MeshOf(gpu, piece.plain),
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
    Scene scene = MakeOpenGround(viewer, orientation);
    for (const Standing& standing : startSign) {
      Placement placement = standing.placement;
      if (sign && &standing == &startSign.front()) {
        placement.position = sign->position;
        placement.orientation = sign->orientation;
      }
      standing.model->AddTo(scene.items, placement, haze);
    }
    for (const Piece& piece : road) {
      const Look look{.fog = haze};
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
      gate.model->AddTo(scene.items, PlaceGate(course, gate.gate, ticks), haze);
    }
    for (const Standing& building : buildings) {
      building.model->AddTo(scene.items, building.placement, haze);
    }
    if (pads) {
      Look look = PadLook(ticks);
      look.fog = haze;
      scene.items.push_back(
          {.mesh = &*pads, .texture = padTexture, .look = look});
    }
    return scene;
  }

  Scene DrawnCourse::MakeOpenGround(
      const math::Vector3& viewer, const math::Orientation& orientation) const {
    Scene scene{
        .camera =
            {
                .position = viewer,
                .orientation = orientation,
                .far = FARTHEST,
            },
        .light = light,
    };
    ground->AddTo(scene.items, GroundAround(viewer), haze);
    for (SceneItem& item : scene.items) {
      item.look.scaleU = LARGER;
      item.look.scaleV = LARGER;
    }
    if (detail.sky) {
      const std::size_t first = scene.items.size();
      sky->AddTo(scene.items, SkyAround(viewer));
      for (std::size_t i = first; i < scene.items.size(); ++i) {
        SceneItem& item = scene.items.at(i);
        item.texture = skyTexture;
        // The sky's foot lies on the texture's edge, at 0, where the
        // opposite edge, the top of the sky, would show as a line.
        constexpr float INSIDE = 4.0f / 256.0f;
        item.look.scaleV = 1.0f - INSIDE;
        item.look.moveV = INSIDE;
      }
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
      AddEffect(scene.items, *models, Effect::SEARCHLIGHT,
                PlaceSearchlight(course, searchlight, ticks), 0.0f, ticks,
                haze);
    }
  }

  const Fog& DrawnCourse::Haze() const {
    return haze;
  }

}  // namespace ace::render
