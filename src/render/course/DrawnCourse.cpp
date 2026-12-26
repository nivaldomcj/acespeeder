#include "render/course/DrawnCourse.hpp"

#include "render/course/CourseMesh.hpp"
#include "render/course/Effects.hpp"
#include "render/course/Horizon.hpp"
#include "render/course/RoadSheet.hpp"
#include "render/course/Scenery.hpp"
#include "render/course/Searchlights.hpp"
#include "render/course/SkyLight.hpp"
#include "render/course/SkyMirror.hpp"
#include "render/course/SkyShadows.hpp"
#include "render/course/SkyTop.hpp"
#include "render/models/SoftShadow.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <numbers>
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

    // What a flame's light does to the road: so many times lighter, less one.
    constexpr Color FLAME_LIGHT{.red = 0.22f, .green = 0.32f, .blue = 0.76f};
    constexpr float FLAME_REACH = 260.0f;

    // A round spot of light that lies flat and is 1 to each side: brightest in
    // its middle and gone at its rim.
    std::vector<Vertex> BuildSpot() {
      constexpr int RINGS = 6;
      constexpr int SIDES = 16;
      const auto corner = [](int ring, int side) {
        const float away = static_cast<float>(ring) / RINGS;
        const float angle =
            2.0f * std::numbers::pi_v<float> * static_cast<float>(side) / SIDES;
        const float left = 1.0f - away * away;
        const float light = left * left;
        return Vertex{
            .position =
                {
                    .x = away * std::sin(angle),
                    .z = away * std::cos(angle),
                },
            .color = {.red = light, .green = light, .blue = light},
        };
      };
      std::vector<Vertex> corners;
      for (int ring = 0; ring < RINGS; ++ring) {
        for (int side = 0; side < SIDES; ++side) {
          const Vertex inner = corner(ring, side);
          const Vertex outer = corner(ring + 1, side + 1);
          corners.insert(corners.end(), {
                                            inner,
                                            corner(ring + 1, side),
                                            outer,
                                            inner,
                                            outer,
                                            corner(ring, side + 1),
                                        });
        }
      }
      return corners;
    }

    // Lies flat and is 1 to each side, with one picture on all of it.
    std::vector<Vertex> BuildSquare() {
      const auto corner = [](float x, float z) {
        return Vertex{
            .position = {.x = x, .z = z},
            .u = 0.5f + 0.5f * x,
            .v = 0.5f + 0.5f * z,
        };
      };
      return {
          corner(-1.0f, -1.0f), corner(-1.0f, 1.0f), corner(1.0f, 1.0f),
          corner(-1.0f, -1.0f), corner(1.0f, 1.0f),  corner(1.0f, -1.0f),
      };
    }

    // How much lower our shadows have a machine drawn, of the 20 it floats over
    // the road. In a full turn a wing tip comes down by up to 4, and by 2 more
    // as it lands: any lower and it would be in the road.
    constexpr float LOWER = 14.0f;

    // Whether they are drawn lower at all.
    bool AreLower(const game::Detail& detail) {
      return detail.shadows >= game::Shadows::SOFT;
    }

    // How far the drawn road may be from the curve the game drives on. The
    // original's rows are so far off in places (BuildRoad) that lower machines
    // would sink into them. This much is accepted: a wing tip in a full turn
    // can touch the road for a moment.
    float FarthestOff(const game::Detail& detail) {
      constexpr float CLOSE = 1.0f;
      return AreLower(detail) ? CLOSE : ANY_DISTANCE;
    }

    // How large the shadows' models are drawn, and with them the soft ones.
    constexpr float SHADOW_SIZE = 20.0f;

    // How bright the glow is around the tunnels' lamps and the pads.
    constexpr float LAMP_GLOW = 1.5f;
    constexpr float PAD_GLOW = 0.6f;

    // What machines mirror under one of the three skies. ground: its color, in
    // which the light from above falls on it.
    assets::Picture SurroundingsOf(ModelCache& models, int set,
                                   const assets::Picture& picture,
                                   const Color& ground, const Color& light) {
      const assets::Model sky = models.Read(std::format("sky{}.x", set));
      const assets::Picture hazy = HazySky(picture);
      const auto top =
          models.Textures().ReadAdded(std::format("skytop{}.bmp", set));
      const DividedSky divided =
          top ? DivideSky(sky) : DividedSky{.around = WholeSky(sky)};
      const std::array<SkyPart, 2> parts{
          {
              {.corners = divided.around, .picture = &hazy},
              {.corners = divided.above, .picture = top ? &*top : &hazy},
          },
      };
      return MirroredSky(parts, SkyAround({}).scale, HorizonOf(picture),
                         {
                             .red = ground.red * light.red,
                             .green = ground.green * light.green,
                             .blue = ground.blue * light.blue,
                         });
    }

  }  // namespace

  DrawnCourse::DrawnCourse(const Gpu& gpu, const game::Course& course,
                           ModelCache& models,
                           const std::vector<Searchlight>& searchlights,
                           std::span<const TintedStretch> tinted,
                           const game::Detail& detail)
      : course(course),
        searchlights(KeepOffTheRoad(course, searchlights)),
        detail(detail),
        beam(gpu, BuildBeam()),
        spot(gpu, BuildSpot()),
        square(gpu, BuildSquare()),
        beamTexture(models.Textures().Find("search.bmp")),
        padTexture(models.Textures().Find("jboard.bmp", nullptr,
                                          Texture::Sizes::OF_SHEET)) {
    const int set = course.scenerySet + 1;
    sky = &models.Get(std::format("sky{}.x", set));
    ground = &models.Get(std::format("ground{}.x", set));
    const std::string skyName = std::format("sky{}.bmp", set);
    skyTexture = models.Textures().Find(skyName, HazySky);
    aboveTexture =
        models.Textures().FindAdded(std::format("skytop{}.bmp", set));
    if (aboveTexture != nullptr) {
      const DividedSky divided =
          DivideSky(models.Read(std::format("sky{}.x", set)));
      skyAround = MeshOf(gpu, divided.around);
      skyAbove = MeshOf(gpu, divided.above);
    }
    const auto picture = models.Textures().Read(skyName);
    haze = RaceHaze(detail.sky && picture ? HorizonOf(*picture) : NO_SKY);
    roadTexture =
        models.Textures().Find(std::format("course{}.bmp", set), RoadSheet);
    original.direction = CourseLight(course).forward;
    light = original;
    const bool hasCourseShadows = detail.shadows == game::Shadows::EVERYTHING;
    const bool hasThrownShadows = AreThrown(detail.shadows);
    const auto groundPicture =
        (detail.skyLight || detail.reflections || hasThrownShadows) &&
                detail.sky && picture
            ? models.Textures().Read(std::format("ground{}.bmp", set))
            : std::nullopt;
    const auto lights = groundPicture
                            ? std::optional(LightsOf(*picture, *groundPicture,
                                                     original.direction))
                            : std::nullopt;
    if (hasThrownShadows) {
      shadows =
          ShadowsUnder(lights ? lights->course : original, hasCourseShadows);
    }
    if (detail.skyLight && lights) {
      skyLight = lights->course;
      light = lights->machines;
    }
    if (detail.reflections && lights) {
      surroundings =
          models.Textures().FindMade(std::format("surroundings{}", set), [&] {
            return SurroundingsOf(models, set, *picture,
                                  ColorOfRows(*groundPicture, 0.0f, 1.0f),
                                  lights->course.above);
          });
    }

    std::vector<RoadPiece> pieces =
        BuildRoad(course, tinted, FarthestOff(detail));
    if (hasCourseShadows) {
      casters = MeshOf(gpu, CastersOf(course, pieces, detail.objects, models));
    }
    for (RoadPiece& piece : pieces) {
      std::ranges::for_each(piece.textured, MoveToRoadSheet);
      const game::CourseSegment& segment = course.segments.at(road.size());
      road.push_back({
          .textured = MeshOf(gpu, piece.textured),
          .plain = MeshOf(gpu, piece.plain),
          .hasLamps = std::ranges::count(segment.surfaces, LAMP_SURFACE) > 0,
          .isTunnel = segment.kind == game::RoadKind::TUNNEL,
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
    for (const std::vector<Vertex>& pad :
         BuildPads(course, FarthestOff(detail))) {
      pads.emplace_back(gpu, pad);
    }
  }

  Scene DrawnCourse::MakeScene(const math::Vector3& viewer,
                               const math::Orientation& orientation,
                               float ticks,
                               const std::optional<math::Pose>& sign) const {
    Scene scene = EmptyScene(viewer, orientation);
    // Where what moves throws its shadow, if all of the course does.
    std::vector<Caster> throwing;
    for (const Standing& standing : startSign) {
      Placement placement = standing.placement;
      if (sign && &standing == &startSign.front()) {
        placement.position = sign->position;
        placement.orientation = sign->orientation;
      }
      standing.model->AddTo(scene.items, placement, haze);
      standing.model->AddTo(throwing, placement);
    }
    AddRoad(scene);
    const std::size_t standing = scene.items.size();
    for (const StandingGate& gate : gates) {
      const Placement placement = PlaceGate(course, gate.gate, ticks);
      gate.model->AddTo(scene.items, placement, haze);
      gate.model->AddTo(throwing, placement);
    }
    for (const Standing& building : buildings) {
      building.model->AddTo(scene.items, building.placement, haze);
    }
    for (std::size_t i = standing; i < scene.items.size(); ++i) {
      scene.items.at(i).look.isUnderSky = skyLight.has_value();
      scene.items.at(i).look.shadowed = Shadowed();
    }
    if (shadows) {
      ThrownShadows& thrown = scene.shadows.emplace(*shadows);
      if (casters) {
        throwing.push_back({.mesh = &*casters});
        thrown.casters = std::move(throwing);
      }
    }
    for (SceneItem& item : scene.items) {
      item.look.catchesLight = true;
    }
    for (SceneItem& item : scene.items) {
      item.look.rushesPast = true;
    }
    // After all that stands before them: what is hidden of them, half of a
    // picture and more, costs nothing then.
    AddGroundAndSky(scene);
    Look padLook = PadLook(ticks);
    padLook.fog = haze;
    padLook.glow = PAD_GLOW;
    padLook.rushesPast = true;
    for (const Mesh& pad : pads) {
      scene.items.push_back(
          {.mesh = &pad, .texture = padTexture, .look = padLook});
    }
    return scene;
  }

  float DrawnCourse::Shadowed() const {
    return shadows ? 1.0f : 0.0f;
  }

  void DrawnCourse::AddRoad(Scene& scene) const {
    for (const Piece& piece : road) {
      // A tunnel has its own lamps, and no sky whose light could throw any
      // shadows.
      const bool isUnderSky = skyLight && !piece.isTunnel;
      const float shadowed = piece.isTunnel ? 0.0f : Shadowed();
      if (piece.textured) {
        scene.items.push_back({
            .mesh = &*piece.textured,
            .texture = roadTexture,
            .look =
                {
                    .fog = haze,
                    .isUnderSky = isUnderSky,
                    .shadowed = shadowed,
                    .glow = piece.hasLamps ? LAMP_GLOW : 0.0f,
                    .glowsInPlaces = piece.hasLamps,
                },
        });
      }
      if (piece.plain) {
        scene.items.push_back({
            .mesh = &*piece.plain,
            .look =
                {
                    .fog = haze,
                    .isUnderSky = isUnderSky,
                    .shadowed = shadowed,
                },
        });
      }
    }
  }

  Scene DrawnCourse::MakeOpenGround(
      const math::Vector3& viewer, const math::Orientation& orientation) const {
    Scene scene = EmptyScene(viewer, orientation);
    AddGroundAndSky(scene);
    return scene;
  }

  Scene DrawnCourse::EmptyScene(const math::Vector3& viewer,
                                const math::Orientation& orientation) const {
    return {
        .camera =
            {
                .position = viewer,
                .orientation = orientation,
                .far = FARTHEST,
            },
        .light = light,
        .skyLight = skyLight.value_or(FULL_LIGHT),
        .surroundings = surroundings,
        .hasGlow = detail.glow,
        .background = detail.sky ? Color{} : NO_SKY,
        // The doors, which every other screen has too.
        .frontLight = original,
    };
  }

  void DrawnCourse::AddGroundAndSky(Scene& scene) const {
    const math::Vector3& viewer = scene.camera.position;
    const std::size_t groundFirst = scene.items.size();
    ground->AddTo(scene.items, GroundAround(viewer), haze);
    const std::size_t skyFirst = scene.items.size();
    for (std::size_t i = groundFirst; i < skyFirst; ++i) {
      Look& look = scene.items.at(i).look;
      look.scaleU = LARGER;
      look.scaleV = LARGER;
      look.isUnderSky = skyLight.has_value();
      look.shadowed = Shadowed();
      look.rushesPast = true;
    }
    if (!detail.sky) {
      return;
    }
    // The sky's foot lies on the texture's edge, at 0, where the opposite
    // edge, the top of the sky, would show as a line.
    constexpr float INSIDE = 4.0f / 256.0f;
    const Look inside{.scaleV = 1.0f - INSIDE, .moveV = INSIDE};
    const Placement placement = SkyAround(viewer);
    if (skyAround && skyAbove) {
      scene.items.push_back({
          .mesh = &*skyAround,
          .texture = skyTexture,
          .placement = placement,
          .look = inside,
      });
      scene.items.push_back({
          .mesh = &*skyAbove,
          .texture = aboveTexture,
          .placement = placement,
      });
      return;
    }
    sky->AddTo(scene.items, placement);
    for (std::size_t i = skyFirst; i < scene.items.size(); ++i) {
      SceneItem& item = scene.items.at(i);
      item.texture = skyTexture;
      item.look.scaleV = inside.scaleV;
      item.look.moveV = inside.moveV;
    }
  }

  void DrawnCourse::AddSearchlights(Scene& scene, float ticks) const {
    if (!detail.lights) {
      return;
    }
    Look look = FrameOf(Effect::SEARCHLIGHT, 0.0f, ticks).look;
    look.fog = haze;
    for (const Searchlight& searchlight : searchlights) {
      Placement placement = TurnedTo(
          scene.camera.position, PlaceSearchlight(course, searchlight, ticks));
      placement.scale = {
          .x = BEAM_RADIUS,
          .y = BEAM_LENGTH,
          .z = BEAM_RADIUS,
      };
      scene.items.push_back({
          .mesh = &beam,
          .texture = beamTexture,
          .placement = placement,
          .look = look,
      });
    }
  }

  void DrawnCourse::AddFlameLight(Scene& scene, const Placement& machine,
                                  float push) const {
    // In the middle of the flame.
    constexpr math::Vector3 PLACE{.y = 8.0f, .z = -45.0f};
    if (!detail.glow || push <= 0.0f) {
      return;
    }
    scene.pointLight = {
        .position = machine.position + ToWorld(PLACE, machine.orientation),
        .color =
            {
                .red = push * FLAME_LIGHT.red,
                .green = push * FLAME_LIGHT.green,
                .blue = push * FLAME_LIGHT.blue,
            },
        .reach = FLAME_REACH,
    };
  }

  void DrawnCourse::AddFlameSpot(Scene& scene, const Placement& machine,
                                 const Placement& shadow, float room) const {
    constexpr float RADIUS = 230.0f;
    // Below the flame, just over the road, on which the pads lie too.
    constexpr math::Vector3 PLACE{.y = -11.0f, .z = -45.0f};
    // Light is added here and doesn't show the road's own colors, so it is
    // as bright as that of a road like most, which is dark.
    constexpr float ROAD = 0.35f;
    // From half as far on it fades.
    constexpr float FARTHEST_SPOT = 5000.0f;
    const float away = Length(shadow.position - scene.camera.position);
    // A machine that jumps takes its light with it.
    const float high = Length(machine.position - shadow.position) / FLAME_REACH;
    const float left = std::max(1.0f - high * high, 0.0f);
    const float bright =
        ROAD * left * left *
        std::clamp(2.0f - 2.0f * away / FARTHEST_SPOT, 0.0f, 1.0f);
    if (!detail.glow || bright <= 0.0f || room <= 0.0f) {
      return;
    }
    scene.items.push_back({
        .mesh = &spot,
        .placement =
            {
                .position =
                    shadow.position + ToWorld(PLACE, shadow.orientation),
                .orientation = shadow.orientation,
                .scale = {.x = std::min(RADIUS, room), .y = 1.0f, .z = RADIUS},
            },
        .look =
            {
                .blend = Blend::ADD,
                .fog = haze,
                .tint =
                    {
                        .red = bright * FLAME_LIGHT.red,
                        .green = bright * FLAME_LIGHT.green,
                        .blue = bright * FLAME_LIGHT.blue,
                    },
            },
    });
  }

  Placement DrawnCourse::Lowered(Placement machine) const {
    if (AreLower(detail)) {
      // Not into the ground, on which one lies that has fallen off.
      const float lower = std::clamp(machine.position.y, 0.0f, LOWER);
      machine.position = machine.position - lower * machine.orientation.up;
    }
    return machine;
  }

  void DrawnCourse::AddCaster(Scene& scene, ModelCache& models, int number,
                              const Placement& machine,
                              const std::optional<Placement>& shadow,
                              float skyOver) const {
    // Under a tunnel's ceiling the sky's light throws none.
    if (!scene.shadows || skyOver <= 0.0f) {
      return;
    }
    std::vector<Caster>& all = scene.shadows->casters;
    const std::size_t first = all.size();
    models.Get(std::format("machine{}.x", number))
        .AddTo(all, MachineAt(machine));
    if (casters || !shadow) {
      return;
    }
    // The road below it stops the light, but throws no shadow itself: without
    // an end the machine's would show again on the ground far below.
    constexpr float SHADOW_OVER_ROAD = 18.0f;
    constexpr float MACHINE = 40.0f;
    constexpr float LEAST_SLOPE = 0.2f;
    const math::Vector3& up = shadow->orientation.up;
    const float high =
        Dot(machine.position - shadow->position, up) + SHADOW_OVER_ROAD;
    const float slope =
        std::max(-Dot(scene.shadows->direction, up), LEAST_SLOPE);
    for (std::size_t i = first; i < all.size(); ++i) {
      all.at(i).reach = (high + MACHINE) / slope;
    }
  }

  void DrawnCourse::AddShadow(Scene& scene, ModelCache& models, int number,
                              const Placement& machine,
                              const std::optional<Placement>& shadow,
                              float skyOver) const {
    AddCaster(scene, models, number, machine, shadow, skyOver);
    if (detail.shadows == game::Shadows::OFF || !shadow) {
      return;
    }
    const std::string file = std::format("shadow{}.x", number);
    if (detail.shadows == game::Shadows::LEGACY) {
      Placement placement = *shadow;
      placement.scale = {.x = SHADOW_SIZE, .y = SHADOW_SIZE, .z = SHADOW_SIZE};
      models.Get(file).AddTo(scene.items, placement, haze);
      return;
    }
    // How much light it takes away at its darkest: less where the machine
    // throws another in the light of the sky.
    constexpr float ALONE = 0.8f;
    constexpr float BESIDE_ANOTHER = 0.45f;
    // Just over the road, on which the pads lie too.
    constexpr math::Vector3 PLACE{.y = -11.5f};
    // A machine that drives is 2 over the original's shadow, before it is drawn
    // lower, and bobs a little. From twice that on it covers less and less of
    // the sky, and more softly.
    constexpr float DRIVING = 4.0f;
    constexpr float HIGHEST = 160.0f;
    constexpr float TWICE_AS_WIDE = 80.0f;
    const math::Vector3 over = machine.position - shadow->position;
    const float high =
        std::max(Dot(over, shadow->orientation.up) + LOWER - DRIVING, 0.0f);
    const float left = std::max(1.0f - high / HIGHEST, 0.0f);
    const float dark =
        left * left *
        (shadows ? std::lerp(ALONE, BESIDE_ANOTHER, skyOver) : ALONE);
    if (dark <= 0.0f) {
      return;
    }
    const float size =
        SHADOW_SIZE * SOFT_SHADOW_REACH * (1.0f + high / TWICE_AS_WIDE);
    scene.items.push_back({
        .mesh = &square,
        .texture = models.Textures().FindMade(
            std::format("soft {}", file),
            [&] { return SoftShadowOf(models.Read(file)); }),
        .placement =
            {
                .position =
                    shadow->position + ToWorld(PLACE, shadow->orientation),
                .orientation = shadow->orientation,
                .scale = {.x = size, .y = 1.0f, .z = size},
            },
        .look =
            {
                .blend = Blend::SHADE,
                .fog = haze,
                .tint = {.red = dark, .green = dark, .blue = dark},
            },
    });
  }

  const Fog& DrawnCourse::Haze() const {
    return haze;
  }

}  // namespace ace::render
