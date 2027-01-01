#include "app/ScreenPictures.hpp"

#include "app/overlay/RaceMap.hpp"
#include "game/base/Ticks.hpp"
#include "game/car/Grid.hpp"
#include "render/course/Effects.hpp"
#include "render/course/SkyMirror.hpp"
#include "render/models/PropModels.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace ace::app {

  namespace {

    using game::ClosingScreen;
    using game::CourseDemoScreen;
    using game::ExitScreen;
    using game::MenuScreen;
    using game::OpeningScreen;
    using game::RaceMode;
    using game::RaceScreen;

    // One function for each kind of screen.
    template <typename... Functions>
    struct Each : Functions... {
      using Functions::operator()...;
    };

    // The scene of a screen around the races, still without its models.
    render::Scene Stage(const math::Pose& camera, const math::Vector3& light) {
      constexpr float FARTHEST = 5000.0f;
      return {
          .camera =
              {
                  .position = camera.position,
                  .orientation = camera.orientation,
                  .far = FARTHEST,
              },
          .light = {.direction = light},
      };
    }

    // The way the menu's light shines. Original: in 0x422d30.
    math::Vector3 MenuLight() {
      return Normalized(math::Vector3{.x = -80.0f, .y = -100.0f, .z = 100.0f});
    }

    // Original: the one color of null_blu.bmp, behind the menu.
    constexpr render::Color MENU_COLOR{
        .red = 15.0f / 255.0f,
        .blue = 31.0f / 255.0f,
    };

    // The opening's ground goes over into the dark. Original: 0x41a7f0.
    constexpr render::Fog OPENING_FOG{.start = 1000.0f, .end = 5000.0f};

    std::optional<math::Pose> TurnedSign(const std::vector<game::Prop>& props) {
      const auto sign = std::ranges::find(props, game::PropKind::START_SIGN,
                                          &game::Prop::kind);
      return sign == props.end() ? std::nullopt : std::optional(sign->pose);
    }

    // Only the last screen has none.
    const game::Doors* DoorsOf(const game::Game& game) {
      return std::visit(Each{
                            [](const ExitScreen& /*screen*/) {
                              return static_cast<const game::Doors*>(nullptr);
                            },
                            [](const auto& screen) -> const game::Doors* {
                              return &screen.DoorsAhead();
                            },
                        },
                        game.CurrentScreen());
    }

    render::Placement PlacementOf(const math::Pose& pose) {
      return {.position = pose.position, .orientation = pose.orientation};
    }

    // What a boost pad, a jump or a ramp does to a machine.
    void AddZone(render::Scene& scene, render::ModelCache& models,
                 const std::optional<RaceScreen::ZoneShown>& zone,
                 const render::Placement& machine, float ticks,
                 const render::Fog& haze) {
      if (!zone) {
        return;
      }
      const auto effect = [&] {
        switch (zone->kind) {
          case game::ZoneKind::BOOST:
            return render::Effect::SPEED;
          case game::ZoneKind::JUMP:
            return render::Effect::JUMP;
          case game::ZoneKind::RAMP:
            return render::Effect::RAMP;
        }
      };
      AddEffect(scene.items, models, effect(), machine, zone->progress, ticks,
                haze);
    }

    std::optional<render::Placement> ShadowOf(const game::CarPicture& car) {
      return car.shadow ? std::optional(PlacementOf(*car.shadow))
                        : std::nullopt;
    }

    // How a race shows its speed: picked from pictures and by playing.
    struct SpeedLook {
      // How much more the picture shows at full rush (RaceScreen::RushOf).
      float wider = 0.0f;
      // How many times as long a flame is then.
      float flame = 1.0f;
      // For how much of a tick a picture is taken, at the usual speed and at
      // full rush: what rushes past is smeared for so long.
      float taken = 0.0f;
      float takenAtRush = 0.0f;
    };

    SpeedLook SpeedLookOf(game::SpeedEffects effects) {
      constexpr float WIDER = 0.1f;
      constexpr float FLAME = 1.5f;
      switch (effects) {
        case game::SpeedEffects::OFF:
          return {};
        case game::SpeedEffects::SOFT:
          return {
              .wider = WIDER,
              .flame = FLAME,
              .taken = 0.08f,
              .takenAtRush = 0.15f,
          };
        case game::SpeedEffects::STRONG:
          return {
              .wider = WIDER,
              .flame = FLAME,
              .taken = 0.15f,
              .takenAtRush = 0.3f,
          };
      }
    }

    void ShowSpeed(render::Scene& scene, const RaceScreen& race,
                   const SpeedLook& look, float part) {
      const float rush = race.RushOf(0, part);
      // The other cameras, a replay's and an ending's, stand somewhere else.
      if (race.IsPlayersCamera()) {
        scene.camera.halfHeight *= 1.0f + look.wider * rush;
      }
      // Nothing is smeared behind the doors: once they have opened, it comes
      // bit by bit.
      constexpr double DOORS_OPEN = 105.0;
      constexpr double COMING = 50.0;
      const auto shown =
          race.IsFlyingBy()
              ? static_cast<float>(std::clamp(
                    (race.ScreenTime() - DOORS_OPEN) / COMING, 0.0, 1.0))
              : 1.0f;
      const math::Vector3 way =
          shown * std::lerp(look.taken, look.takenAtRush, rush) *
          (race.Camera().At(1.0f).position - race.Camera().At(0.0f).position);
      if (Length(way) > 0.0f) {
        scene.rush = way;
      }
    }

    // The others, after the player's machine, as the original draws them:
    // their flames at full size, and longer in a rush, up to so many times
    // (flame). The original gives them no shadow and leaves out those 4,000
    // units away. Original: 0x413aeb, in Race_Draw.
    void AddRivals(render::Scene& scene, render::ModelCache& models,
                   const RaceScreen& race, const game::Course& course,
                   const render::DrawnCourse& around, float part, float ticks,
                   float flame) {
      const render::Fog& haze = around.Haze();
      constexpr float FULL_PUSH = 1.0f;
      for (int car = 1; car < game::CARS; ++car) {
        const game::CarPicture picture = race.PictureOf(car, part);
        const render::Placement machine =
            around.Lowered(PlacementOf(picture.machine));
        const int number = race.MachineOf(car) + 1;
        const float skyOver = render::SkyOver(course, race.SegmentOf(car),
                                              picture.machine.position);
        around.AddShadow(scene, models, number, machine, ShadowOf(picture),
                         skyOver);
        AddMachine(scene.items, models, number, machine, FULL_PUSH, ticks, haze,
                   skyOver, std::lerp(1.0f, flame, race.RushOf(car, part)));
        if (const auto shadow = ShadowOf(picture)) {
          around.AddFlameSpot(scene, machine, *shadow,
                              race.RoomBeside(course, car));
        }
        AddZone(scene, models, race.ZoneOn(course, car, part), machine, ticks,
                haze);
      }
    }

  }  // namespace

  render::Smoothing SmoothingOf(const game::Graphics& graphics) {
    // Without smooth edges the original's textures flicker far away, as they do
    // there. Four times as large they would do so much more, and the smaller
    // sizes cost nothing.
    return {
        .samples = std::max(2 * graphics.smoothing, 1),
        .isSmoothFarAway = graphics.smoothing > 0 || graphics.enlargedTextures,
    };
  }

  ScreenPictures::ScreenPictures(const render::Gpu& gpu,
                                 const std::filesystem::path& data,
                                 assets::GameText texts, render::Font font,
                                 bool hasEnlarged)
      : gpu(&gpu),
        originals(gpu, data),
        enlarged(gpu, data, render::TextureSet::ENLARGED),
        hasEnlarged(hasEnlarged),
        texts(std::move(texts)),
        painter(gpu, data / "textures", std::move(font)),
        particles(gpu) {
    BringModels();
  }

  render::ModelCache& ScreenPictures::Models() {
    return hasEnlarged ? enlarged : originals;
  }

  void ScreenPictures::BringModels() {
    // Brings the models of the other screens over now, not with the first
    // picture of each.
    render::ModelCache& models = Models();
    std::vector<render::SceneItem> unused;
    for (int kind = 0; kind <= static_cast<int>(game::PropKind::ROLL); ++kind) {
      AddProp(unused, models, {.kind = static_cast<game::PropKind>(kind)});
    }
    const auto addBoth = [&](const game::Prop& prop) {
      AddProp(unused, models, prop);
      AddClosedProp(unused, models, prop);
    };
    for (int number = 0; number < game::MACHINES; ++number) {
      addBoth({.kind = game::PropKind::MACHINE, .number = number});
    }
    for (int number = 0; number < game::STAGES; ++number) {
      addBoth({.kind = game::PropKind::STAGE_BOARD, .number = number});
    }
    AddDoors(unused, models, game::Doors{}, 1.0f, {});
    using render::Effect;
    for (const Effect effect :
         {Effect::SPEED, Effect::JUMP, Effect::RAMP, Effect::RING}) {
      AddEffect(unused, models, effect, {}, 0.0f, 0.0f);
    }
    static_cast<void>(models.Textures().Find("fire.bmp"));
    static_cast<void>(models.Textures().Find("smoke.bmp"));
  }

  void ScreenPictures::BringMachines() {
    // Every machine, not with the first picture: the others show any of
    // them.
    std::vector<render::SceneItem> unused;
    for (int machine = 1; machine <= game::MACHINES; ++machine) {
      AddMachine(unused, Models(), machine, {}, 0.0f, 0.0f);
    }
  }

  bool ScreenPictures::SetTextures(bool isEnlarged) {
    if (isEnlarged == hasEnlarged) {
      return false;
    }
    hasEnlarged = isEnlarged;
    BringModels();
    // The next race can be on the same course, which isn't prepared again.
    if (loaded) {
      BringMachines();
    }
    return true;
  }

  void ScreenPictures::Prepare(const game::Course& next) {
    // Built when the race or course demo dresses it.
    loaded = next;
    map.emplace(*gpu, next);
    dressing.reset();
    course.reset();
    // Now, while time stands still.
    BringMachines();
  }

  bool ScreenPictures::Dress(const game::Game& game) {
    const bool hasOthers =
        SetTextures(game.Saved().options.graphics.enlargedTextures);
    const game::CourseDressing* next = std::visit(
        Each{
            [](const RaceScreen& race) { return &race.Dressing(); },
            [](const CourseDemoScreen& demo) { return &demo.Dressing(); },
            [](const auto& /*other*/) {
              return static_cast<const game::CourseDressing*>(nullptr);
            },
        },
        game.CurrentScreen());
    const game::Detail wanted = DetailOf(game.Saved().options.graphics);
    if (next == nullptr || !loaded || (dressing == *next && detail == wanted)) {
      return hasOthers;
    }
    dressing = *next;
    detail = wanted;
    const render::DrawnCourse& dressed = course.emplace(
        *gpu, *loaded, Models(), next->searchlights, next->tinted, wanted);
    // As with the machines themselves: not with the first picture.
    render::Scene unused;
    for (int machine = 1; machine <= game::MACHINES; ++machine) {
      dressed.AddShadow(unused, Models(), machine, {}, render::Placement{},
                        1.0f);
    }
    return true;
  }

  render::Scene ScreenPictures::Draw(const game::Game& game, float part,
                                     const PictureFrame& frame) {
    // The app dresses the course before, to restart its clock after.
    Dress(game);
    const auto* const race = std::get_if<RaceScreen>(&game.CurrentScreen());
    const bool isPaused =
        race != nullptr && race->CurrentPhase() == RaceScreen::Phase::PAUSE;
    if (isPaused) {
      // No next tick is on its way: all stands where the last one left it.
      part = 1.0f;
    }
    render::Scene scene = DrawModels(game, part);
    // It can begin while the doors are shut, which would hide its words.
    scene.areFlatsOverFront = isPaused;
    scene.aspect = frame.aspect;
    if (const game::Doors* const doors = DoorsOf(game)) {
      AddDoors(scene.front, Models(), *doors, part,
               {
                   .position = scene.camera.position,
                   .orientation = scene.camera.orientation,
               },
               frame.aspect);
    }
    AddMap(scene, game, part, frame);
    if (race != nullptr && race->CurrentPhase() == RaceScreen::Phase::FLY_BY) {
      // The first of these is behind the doors, as with the map.
      painter.Ready(RaceLetters(texts), frame);
    }
    painter.Add(scene.flats, OverlayOf(game, part, frame), frame);
    return scene;
  }

  void ScreenPictures::AddMap(render::Scene& scene, const game::Game& game,
                              float part, const PictureFrame& frame) {
    const auto* const race = std::get_if<RaceScreen>(&game.CurrentScreen());
    if (race == nullptr || !map || !game.Saved().options.showsMap) {
      return;
    }
    // Drawn in the fly-by, before it shows, so that no picture of the race
    // has to wait for it.
    map->SetScale(frame.scale);
    if (const auto shown =
            RaceMapOf(*race, game.Setup().mode, map->Map(), part, frame.room)) {
      map->Add(scene.flats, *shown, frame);
    }
  }

  Overlay ScreenPictures::OverlayOf(const game::Game& game, float part,
                                    const PictureFrame& frame) const {
    const game::RaceSetup& setup = game.Setup();
    return std::visit(
        Each{
            [&](const RaceScreen& race) {
              return RaceOverlay(race, game.CurrentCourse(), setup,
                                 game.Saved(), texts, part, frame);
            },
            [&](const MenuScreen& menu) {
              return MenuOverlay(menu, game.Replays(), game.Saved(), texts,
                                 part);
            },
            [&](const CourseDemoScreen& demo) {
              return DemoOverlay(demo, setup.course, texts, part, frame);
            },
            [&](const ClosingScreen& closing) {
              return ClosingOverlay(closing, texts);
            },
            [](const auto& /*none*/) { return Overlay{}; },
        },
        game.CurrentScreen());
  }

  render::Scene ScreenPictures::DrawModels(const game::Game& game, float part) {
    const auto addModels = [&](render::Scene& scene, const auto& screen,
                               const std::optional<render::Fog>& fog = {}) {
      for (const game::Prop& prop : screen.Models().At(part)) {
        AddProp(scene.items, Models(), prop, fog);
      }
    };
    return std::visit(
        Each{
            [&](const OpeningScreen& opening) {
              render::Scene scene =
                  Stage(opening.Camera().At(part), opening.Light());
              addModels(scene, opening, OPENING_FOG);
              return scene;
            },
            [&](const MenuScreen& menu) {
              render::Scene scene = Stage(MenuScreen::Camera(), MenuLight());
              scene.background = MENU_COLOR;
              for (const game::Prop& prop : menu.Models().At(part)) {
                if (menu.IsClosed(prop.kind, prop.number, game.Saved())) {
                  AddClosedProp(scene.items, Models(), prop);
                } else {
                  AddProp(scene.items, Models(), prop);
                }
              }
              return scene;
            },
            // Dressed above, both have their course.
            [&](const RaceScreen& race) {
              return course ? DrawRace(game, race, *course, part)
                            : render::Scene{};
            },
            [&](const CourseDemoScreen& demo) {
              return course ? DrawDemo(demo, *course, part) : render::Scene{};
            },
            [&](const ClosingScreen& closing) {
              render::Scene scene =
                  Stage(ClosingScreen::Camera(), ClosingScreen::Light());
              addModels(scene, closing);
              return scene;
            },
            [](const ExitScreen& /*screen*/) { return render::Scene{}; },
        },
        game.CurrentScreen());
  }

  render::Scene ScreenPictures::DrawRace(const game::Game& game,
                                         const RaceScreen& race,
                                         const render::DrawnCourse& around,
                                         float part) {
    const float ticks = game::TicksAt(race.Ticks(), part);
    const math::Pose camera = race.Camera().At(part);
    const game::CarPicture car = race.PictureOfCar(part);
    render::Scene scene =
        around.MakeScene(camera.position, camera.orientation, ticks);
    const SpeedLook speed = SpeedLookOf(detail.speedEffects);
    const game::Course& road = game.CurrentCourse();
    const int number = game.Setup().machine + 1;
    const render::Placement machine = around.Lowered(PlacementOf(car.machine));
    const float skyOver =
        render::SkyOver(road, race.SegmentOf(0), car.machine.position);
    around.AddShadow(scene, Models(), number, machine, ShadowOf(car), skyOver);
    AddMachine(scene.items, Models(), number, machine, car.push, ticks,
               around.Haze(), skyOver,
               std::lerp(1.0f, speed.flame, race.RushOf(0, part)));
    AddZone(scene, Models(), race.ZoneOn(road, 0, part), machine, ticks,
            around.Haze());
    // Without power it burns where it is drawn. One that has fallen off does so
    // on the ground, where the game has it.
    const math::Vector3 away =
        race.FailureOf() == RaceScreen::Failure::POWER_DOWN
            ? machine.position - car.machine.position
            : math::Vector3{};
    if (const auto ring = race.RingAround(part)) {
      render::Placement place = PlacementOf(ring->pose);
      place.position = place.position + away;
      AddEffect(scene.items, Models(), render::Effect::RING, place,
                ring->progress, ticks, around.Haze());
    }
    around.AddFlameLight(scene, machine, car.push);
    AddRivals(scene, Models(), race, road, around, part, ticks, speed.flame);
    around.AddSearchlights(scene, ticks);
    ShowSpeed(scene, race, speed, part);
    particles.Add(scene.items, Models().Textures(), race.SparksOff(),
                  {
                      .position = machine.position,
                      .orientation = machine.orientation,
                  },
                  camera.orientation, part);
    particles.Add(scene.items, Models().Textures(), race.SmokeOver(), away,
                  camera.orientation, part);
    // It comes out of the machine as it is drawn.
    if (detail.damageSmoke) {
      particles.Add(scene.items, Models().Textures(), race.SmokeBehind(),
                    machine.position - car.machine.position, camera.orientation,
                    part);
    }
    return scene;
  }

  render::Scene ScreenPictures::DrawDemo(const CourseDemoScreen& demo,
                                         const render::DrawnCourse& around,
                                         float part) {
    using Part = CourseDemoScreen::Part;
    const float ticks = game::TicksAt(demo.Ticks(), part);
    const math::Pose camera = demo.Camera().At(part);
    const std::vector<game::Prop> props = demo.Models().At(part);
    render::Scene scene;
    switch (demo.ShownPart()) {
      case Part::FLIGHT:
        scene = around.MakeOpenGround(camera.position, camera.orientation);
        break;
      case Part::TUNNEL:
        // Nothing but the sign and the tunnel, in the course's light.
        scene = around.MakeOpenGround(camera.position, camera.orientation);
        scene.items.clear();
        // The tunnel ends somewhere past that.
        scene.camera.far = render::Camera{}.far;
        for (const game::Prop& prop : props) {
          AddProp(scene.items, Models(), prop);
        }
        break;
      case Part::DRIVE:
      case Part::SIGN:
      case Part::CLOSING:
        scene = around.MakeScene(camera.position, camera.orientation, ticks,
                                 TurnedSign(props));
        around.AddSearchlights(scene, ticks);
        break;
    }
    return scene;
  }

}  // namespace ace::app
