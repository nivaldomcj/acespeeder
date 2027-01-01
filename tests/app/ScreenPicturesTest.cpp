#include "MadeBitmap.hpp"
#include "app/ScreenPictures.hpp"
#include "app/display/PictureFrame.hpp"
#include "app/overlay/RaceMap.hpp"
#include "assets/files/Files.hpp"
#include "game/GamePlayer.hpp"
#include "game/MadeCourse.hpp"
#include "render/MadeData.hpp"
#include "render/MadeFont.hpp"
#include "render/TestGpu.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

using ace::app::PictureFrame;
using ace::app::ScreenPictures;
using ace::assets::GameText;
using ace::game::ClosingScreen;
using ace::game::Control;
using ace::game::ControlSet;
using ace::game::CourseDemoScreen;
using ace::game::CourseNumber;
using ace::game::Game;
using ace::game::MenuScreen;
using ace::game::OpeningScreen;
using ace::game::RaceScreen;
using ace::render::Scene;
using ace::tests::MadeData;
using ace::tests::MadeTexts;
using ace::tests::Script;
using ace::tests::TestGpu;
using ace::tests::ThroughMenu;
using Choice = ace::game::MenuScreen::Choice;

namespace {

  void Run(Game& game, int ticks, const ControlSet& held = {}) {
    for (int i = 0; i < ticks; ++i) {
      game.Advance(held);
    }
  }

  void Play(Game& game, const Script& script) {
    for (const ControlSet& held : script.Ticks()) {
      game.Advance(held);
    }
  }

  // Waits until the doors have closed and the game needs a course.
  void WaitForDoors(Game& game) {
    constexpr int LONGEST = 100;
    for (int tick = 0; !game.NeededCourse(); ++tick) {
      REQUIRE(tick < LONGEST);
      game.Advance({});
    }
  }

  // From the start to a race in Practice, whose course the game then needs.
  void GoToPractice(Game& game, int course = 0) {
    while (!std::holds_alternative<MenuScreen>(game.CurrentScreen())) {
      game.Advance({});
    }
    Play(game, ThroughMenu({
                   .mode = Choice::PRACTICE,
                   .course = CourseNumber::At(course),
               }));
    WaitForDoors(game);
  }

}  // namespace

namespace {

  // The game's data with every model a screen shows.
  MadeData AllModels() {
    std::vector<std::string> names{
        "sky1.x",    "ground1.x",  "title.x", "titbar.x", "backfire.x",
        "search.x",  "menuback.x", "stage.x", "board.x",  "box.x",
        "tt.x",      "nn.x",       "gro.x",   "pro.x",    "tunnel.x",
        "endroll.x", "doora.x",    "doorb.x", "speed.x",  "jumpup.x",
        "special.x", "ring.x",
    };
    for (int number = 1; number <= 8; ++number) {
      names.push_back(std::format("machine{}.x", number));
      names.push_back(std::format("shadow{}.x", number));
      names.push_back(std::format("board{}.x", number));
    }
    return MadeData(names, {
                               "power.bmp",
                               "ace.bmp",
                               "info.bmp",
                               "remix.bmp",
                           });
  }

  ace::render::Font MadeGameFont() {
    return {ace::tests::MadeFont(), "made.ttf"};
  }

  // A saved game whose player likes the original's shadows, which are where the
  // game says.
  ace::game::SaveData WithLegacyShadows() {
    ace::game::SaveData save;
    save.options.graphics.shadows = ace::game::Shadows::LEGACY;
    return save;
  }

  // How many things a scene shows at this place.
  std::ptrdiff_t ItemsAt(const Scene& scene,
                         const ace::math::Vector3& position) {
    return std::ranges::count_if(scene.items, [&](const auto& item) {
      return item.placement.position == position;
    });
  }

}  // namespace

TEST_CASE("the menu shows what isn't open in grey") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  ace::game::SaveData save;
  save.bestRanks.at(0) = ace::game::Rank::F;
  Game game(1, {}, save);
  const auto menu = [&game]() -> const MenuScreen& {
    return std::get<MenuScreen>(game.CurrentScreen());
  };
  while (!std::holds_alternative<MenuScreen>(game.CurrentScreen())) {
    game.Advance({});
  }
  // The numbers of those of a kind that are in dark grey.
  const auto greys = [&](ace::game::PropKind kind) {
    constexpr float DARK = 0.5f;
    const Scene scene = pictures.Draw(game, 1.0f);
    std::set<int> numbers;
    for (const ace::game::Prop& prop : menu().Models().Now()) {
      if (prop.kind != kind) {
        continue;
      }
      const auto item = std::ranges::find_if(
          scene.items, [&prop](const ace::render::SceneItem& shown) {
            return shown.placement.position == prop.pose.position;
          });
      REQUIRE(item != scene.items.end());
      const ace::render::Color& tint = item->look.tint;
      if (tint.red == tint.green && tint.green == tint.blue &&
          tint.red < DARK) {
        numbers.insert(prop.number);
      }
    }
    return numbers;
  };
  const auto press = [&game] {
    Run(game, 1, {Control::BUTTON});
    Run(game, 60);
  };
  Run(game, 60);
  press();
  CHECK(greys(ace::game::PropKind::MODE_BOX).empty());
  press();
  REQUIRE(menu().CurrentPage() == MenuScreen::Page::MACHINES);
  CHECK(greys(ace::game::PropKind::MACHINE) == std::set{5, 6, 7});
  press();
  REQUIRE(menu().CurrentPage() == MenuScreen::Page::STAGES);
  CHECK(greys(ace::game::PropKind::STAGE_BOARD) == std::set{2, 3, 4, 5});
}

TEST_CASE("a race shows its course and its machine, from its camera") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  Game game(1, {}, WithLegacyShadows());
  GoToPractice(game);
  REQUIRE(game.NeededCourse().has_value());
  pictures.Prepare(ace::tests::RingCourse());
  game.GiveCourse(ace::tests::RingCourse());
  Run(game, 10);

  const auto& race = std::get<RaceScreen>(game.CurrentScreen());
  const Scene last = pictures.Draw(game, 1.0f);
  CHECK(last.camera.position == race.Camera().Now().position);
  // The machine, after its shadow.
  CHECK(ItemsAt(last, race.PictureOfCar(1.0f).machine.position) == 1);
  const auto shadow = race.PictureOfCar(1.0f).shadow;
  REQUIRE(shadow.has_value());
  CHECK(ItemsAt(last, shadow.value_or(ace::math::Pose{}).position) == 1);

  // Halfway between two ticks both are halfway.
  const Scene half = pictures.Draw(game, 0.5f);
  CHECK(half.camera.position == race.Camera().At(0.5f).position);
  CHECK(half.camera.position != last.camera.position);
  CHECK(ItemsAt(half, race.PictureOfCar(0.5f).machine.position) == 1);
}

TEST_CASE("a race shows the others however far away they are") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  Game game(1, {}, WithLegacyShadows());
  GoToPractice(game);
  // On a ring this wide the others start up to a quarter of it ahead.
  pictures.Prepare(ace::tests::WideRing());
  game.GiveCourse(ace::tests::WideRing());
  // Until the camera has come down to the player's car.
  Run(game, 100);

  const auto& race = std::get<RaceScreen>(game.CurrentScreen());
  const Scene scene = pictures.Draw(game, 0.5f);
  int far = 0;
  for (int car = 1; car < ace::game::CARS; ++car) {
    INFO("car " << car);
    const ace::game::CarPicture picture = race.PictureOf(car, 0.5f);
    const ace::math::Vector3 place = picture.machine.position;
    CHECK(ItemsAt(scene, place) == 1);
    // Each with a shadow of its own, which the original gives the player's
    // machine alone.
    REQUIRE(picture.shadow.has_value());
    CHECK(ItemsAt(scene, picture.shadow.value_or(ace::math::Pose{}).position) ==
          1);
    // Farther than the original shows them.
    far += Length(place - scene.camera.position) > 4000.0f ? 1 : 0;
  }
  CHECK(far > 0);
  // The player's flame lights the road as it pushes. The others' cast a spot
  // of light each, but those that are far away.
  CHECK(scene.pointLight.has_value() == race.PictureOfCar(0.5f).push > 0.0f);
  int near = 0;
  for (int car = 1; car < ace::game::CARS; ++car) {
    const ace::math::Vector3 place = race.PictureOf(car, 0.5f).machine.position;
    near += Length(place - scene.camera.position) < 5000.0f ? 1 : 0;
  }
  CHECK(std::ranges::count_if(scene.items, [](const auto& item) {
          return item.look.blend == ace::render::Blend::ADD &&
                 item.texture == nullptr && item.placement.scale.z == 230.0f;
        }) == near);
}

TEST_CASE("each machine mirrors the sky unless it is in a tunnel itself") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  Game game(1);
  GoToPractice(game);
  // The player starts in the middle of the last segment.
  ace::game::Course course = ace::tests::WideRing();
  constexpr int TUNNEL = 3;
  ace::tests::SetKind(course.segments.at(TUNNEL), ace::game::RoadKind::TUNNEL);
  pictures.Prepare(course);
  game.GiveCourse(course);
  Run(game, 10);
  const auto& race = std::get<RaceScreen>(game.CurrentScreen());
  const Scene scene = pictures.Draw(game, 1.0f);
  int outside = 0;
  for (int car = 0; car < ace::game::CARS; ++car) {
    CAPTURE(car);
    // Drawn a little lower than it is.
    const auto pose = race.PictureOf(car, 1.0f).machine;
    const auto machine =
        std::ranges::find_if(scene.items, [&](const auto& item) {
          const auto below = pose.position - item.placement.position;
          return item.look.mirror &&
                 item.placement.orientation == pose.orientation &&
                 Length(below) < 20.0f &&
                 Dot(below, pose.orientation.up) > 0.0f;
        });
    REQUIRE(machine != scene.items.end());
    const float before =
        machine->look.mirror.value_or(ace::render::Mirror{}).before;
    if (race.SegmentOf(car) == TUNNEL) {
      CHECK(before < 0.5f);
    } else {
      CHECK(before == 0.5f);
      ++outside;
    }
    if (car == 0) {
      CHECK(race.SegmentOf(car) == TUNNEL);
      CHECK(before == 0.0f);
    }
  }
  CHECK(outside > 0);
}

TEST_CASE("a machine that fell off lies on the ground, in its explosion") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  // With the machines' shadows, for which they are drawn lower over a road.
  Game game(1);
  GoToPractice(game);
  // The road ends at the line, and the player's car doesn't get over the gap.
  ace::game::Course course = ace::tests::StraightCourse();
  ace::tests::SetKind(course.segments.front(), ace::game::RoadKind::GAP);
  pictures.Prepare(course);
  game.GiveCourse(course);
  const auto race = [&]() -> const RaceScreen& {
    return std::get<RaceScreen>(game.CurrentScreen());
  };
  constexpr int LONGEST = 3000;
  for (int tick = 0; !race().RingAround(1.0f); ++tick) {
    REQUIRE(tick < LONGEST);
    Run(game, 1);
  }
  Run(game, 2);
  const auto machine = race().PictureOfCar(1.0f).machine.position;
  REQUIRE(machine.y == 0.0f);
  const Scene scene = pictures.Draw(game, 1.0f);
  CHECK(ItemsAt(scene, machine) >= 1);
  const auto ring = race().RingAround(1.0f);
  REQUIRE(ring.has_value());
  CHECK(ItemsAt(scene, ring.value_or(RaceScreen::RingShown{}).pose.position) >=
        1);
  // The smoke starts there too.
  const auto puffs = race().SmokeOver().Puffs();
  REQUIRE(!puffs.empty());
  CHECK(ItemsAt(scene, puffs.front().At(1.0f)) >= 1);
}

TEST_CASE("a machine without power has its ring and smoke where it is drawn") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  Game game(1);
  GoToPractice(game);
  // Along a wall until there is no power left.
  ace::game::Course course = ace::tests::WideRing();
  // Time enough for that, also for the others, whose place depends on it.
  course.baseTime *= 10.0;
  course.rivalTime *= 10.0f;
  pictures.Prepare(course);
  game.GiveCourse(course);
  const auto race = [&]() -> const RaceScreen& {
    return std::get<RaceScreen>(game.CurrentScreen());
  };
  constexpr int LONGEST = 20'000;
  for (int tick = 0; !race().RingAround(1.0f); ++tick) {
    REQUIRE(tick < LONGEST);
    Run(game, 1, {Control::BUTTON, Control::LEFT});
  }
  REQUIRE(race().FailureOf() == RaceScreen::Failure::POWER_DOWN);
  // What it trailed until then came out of it as it is drawn, too.
  const auto trail = race().SmokeBehind().Puffs();
  REQUIRE(!trail.empty());
  const ace::math::Vector3 newest =
      trail.back().At(1.0f) -
      14.0f * race().PictureOfCar(1.0f).machine.orientation.up;
  const Scene wreck = pictures.Draw(game, 1.0f);
  CHECK(std::ranges::any_of(wreck.items, [&](const auto& item) {
    return Length(item.placement.position - newest) < 0.01f;
  }));
  Run(game, 2);
  const Scene scene = pictures.Draw(game, 1.0f);
  const auto lower = [&](const ace::math::Vector3& place) {
    return place - 14.0f * race().PictureOfCar(1.0f).machine.orientation.up;
  };
  const auto isAt = [&](const ace::math::Vector3& place) {
    return std::ranges::any_of(scene.items, [&](const auto& item) {
      return Length(item.placement.position - place) < 0.01f;
    });
  };
  const auto ring = race().RingAround(1.0f);
  CHECK(isAt(lower(race().PictureOfCar(1.0f).machine.position)));
  CHECK(isAt(lower(ring.value_or(RaceScreen::RingShown{}).pose.position)));
  const auto puffs = race().SmokeOver().Puffs();
  REQUIRE(!puffs.empty());
  CHECK(isAt(lower(puffs.front().At(1.0f))));
}

TEST_CASE("a damaged machine's smoke is drawn unless the player wants none") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  const bool isOn = GENERATE(true, false);
  ace::game::SaveData save = WithLegacyShadows();
  save.options.graphics.damageSmoke = isOn;
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  Game game(1, {}, save);
  GoToPractice(game);
  const ace::game::Course course = ace::tests::WideRing();
  pictures.Prepare(course);
  game.GiveCourse(course);
  const auto puffs = [&] {
    return std::get<RaceScreen>(game.CurrentScreen()).SmokeBehind().Puffs();
  };
  constexpr int LONGEST = 3000;
  for (int tick = 0; puffs().empty(); ++tick) {
    REQUIRE(tick < LONGEST);
    Run(game, 1, {Control::BUTTON, Control::LEFT});
  }
  CHECK((ItemsAt(pictures.Draw(game, 1.0f), puffs().back().At(1.0f)) == 1) ==
        isOn);
}

TEST_CASE("all that belongs to a machine is drawn as much lower as it is") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  // The same race, once with the machines where the game has them.
  struct Shown {
    ScreenPictures pictures;
    Game game;
  };
  const auto start = [&](ace::game::Shadows kind) {
    ace::game::SaveData save;
    save.options.graphics.shadows = kind;
    Shown shown{
        .pictures = ScreenPictures(gpu.Get(), data.Path(),
                                   GameText(MadeTexts()), MadeGameFont()),
        .game = Game(1, {}, save),
    };
    GoToPractice(shown.game);
    ace::game::Course course = ace::tests::WideRing();
    // All of the first segment boosts.
    course.zones = {{.end = 1.0f, .right = 1.0f}};
    shown.pictures.Prepare(course);
    shown.game.GiveCourse(course);
    return shown;
  };
  Shown there = start(ace::game::Shadows::LEGACY);
  Shown lower = start(ace::game::Shadows::SOFT);
  bool hasSparks = false;
  bool hasZone = false;
  constexpr int LONGEST = 3000;
  for (int tick = 0; !hasSparks || !hasZone; ++tick) {
    REQUIRE(tick < LONGEST);
    Run(there.game, 1, {Control::BUTTON, Control::LEFT});
    Run(lower.game, 1, {Control::BUTTON, Control::LEFT});
    const auto& race = std::get<RaceScreen>(there.game.CurrentScreen());
    const bool isBoosted =
        race.ZoneOn(there.game.CurrentCourse(), 0, 1.0f).has_value();
    const bool isHit = !race.SparksOff().Flying().empty();
    if ((!isBoosted || hasZone) && (!isHit || hasSparks)) {
      continue;
    }
    hasZone = hasZone || isBoosted;
    hasSparks = hasSparks || isHit;
    const ace::game::CarPicture car = race.PictureOfCar(1.0f);
    const auto shadow = car.shadow.value_or(ace::math::Pose{}).position;
    const Scene before = there.pictures.Draw(there.game, 1.0f);
    const Scene after = lower.pictures.Draw(lower.game, 1.0f);
    int around = 0;
    for (const auto& item : before.items) {
      const auto place = item.placement.position;
      constexpr float NEAR = 55.0f;
      if (Length(place - car.machine.position) > NEAR || place == shadow) {
        continue;
      }
      ++around;
      const auto wanted = place - 14.0f * car.machine.orientation.up;
      CHECK(std::ranges::any_of(after.items, [&](const auto& other) {
        return other.mesh != nullptr && other.look.blend == item.look.blend &&
               Length(other.placement.position - wanted) < 0.01f;
      }));
    }
    // The machine, its flame, and what is new.
    CHECK(around >= 3);
  }
}

TEST_CASE("a race shows its speed as much as the player wants") {
  using ace::game::SpeedEffects;
  const TestGpu gpu;
  const MadeData data = AllModels();
  const auto effects =
      GENERATE(SpeedEffects::OFF, SpeedEffects::SOFT, SpeedEffects::STRONG);
  CAPTURE(static_cast<int>(effects));
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  ace::game::SaveData save;
  save.options.graphics.speedEffects = effects;
  Game game(1, {}, save);
  GoToPractice(game);
  ace::game::Course course = ace::tests::StraightCourse();
  course.zones = {{.segment = 1, .end = 0.5f, .right = 1.0f}};
  pictures.Prepare(course);
  game.GiveCourse(course);
  const auto race = [&]() -> const RaceScreen& {
    return std::get<RaceScreen>(game.CurrentScreen());
  };
  // How far the viewer goes while a picture is taken, in ticks.
  const auto taken = [&](const Scene& scene) {
    const float tick = Length(race().Camera().At(1.0f).position -
                              race().Camera().At(0.0f).position);
    return Length(scene.rush.value_or(ace::math::Vector3{})) / tick;
  };
  // How long the player's flame is: the light that is added right behind it.
  const auto flame = [&](const Scene& scene) {
    float longest = 0.0f;
    const auto car = race().PictureOfCar(1.0f).machine;
    for (const auto& item : scene.items) {
      if (item.look.blend == ace::render::Blend::ADD &&
          item.placement.scale.x == 24.0f &&
          Length(item.placement.position - car.position) < 40.0f) {
        longest = std::max(longest, item.placement.scale.z);
      }
    }
    return longest;
  };
  constexpr int LONGEST = 3000;
  const auto runUntil = [&](const auto& isThere) {
    for (int tick = 0; !isThere(); ++tick) {
      REQUIRE(tick < LONGEST);
      Run(game, 1, {Control::BUTTON});
    }
  };
  // Behind the doors nothing is smeared yet.
  CHECK(!pictures.Draw(game, 1.0f).rush);
  runUntil([&] {
    return race().CurrentPhase() == RaceScreen::Phase::RACE &&
           race().RaceTicks() > 20;
  });
  REQUIRE(race().RushOf(0, 1.0f) == 0.0f);
  const bool isOff = effects == SpeedEffects::OFF;
  const bool isStrong = effects == SpeedEffects::STRONG;
  const Scene usual = pictures.Draw(game, 1.0f);
  CHECK(usual.camera.halfHeight == 0.75f);
  CHECK(flame(usual) == 32.0f);
  CHECK(usual.rush.has_value() == !isOff);
  if (!isOff) {
    CHECK(std::abs(taken(usual) - (isStrong ? 0.15f : 0.08f)) < 0.001f);
  }
  runUntil([&] { return race().RushOf(0, 1.0f) > 0.95f; });
  const Scene rushing = pictures.Draw(game, 1.0f);
  if (isOff) {
    CHECK(rushing.camera.halfHeight == 0.75f);
    CHECK(flame(rushing) == 32.0f);
    CHECK(!rushing.rush);
  } else {
    CHECK(rushing.camera.halfHeight > 0.75f * 1.09f);
    CHECK(flame(rushing) > 32.0f * 1.45f);
    CHECK(taken(rushing) > (isStrong ? 0.29f : 0.145f));
  }
  // The course rushes past. The machine, as low as it is drawn, doesn't, nor
  // does the sky, which goes along with the viewer.
  const auto car = race().PictureOfCar(1.0f).machine;
  int rushingPast = 0;
  int machines = 0;
  int skies = 0;
  for (const auto& item : rushing.items) {
    rushingPast += item.look.rushesPast ? 1 : 0;
    const auto place = item.placement.position;
    const bool isMachine =
        item.placement.scale.x == 18.0f && Length(place - car.position) < 20.0f;
    const bool isSky = item.placement.scale.x > 1000.0f &&
                       place.x == rushing.camera.position.x &&
                       place.z == rushing.camera.position.z;
    if (isMachine || isSky) {
      CHECK(!item.look.rushesPast);
    }
    machines += isMachine ? 1 : 0;
    skies += isSky ? 1 : 0;
  }
  CHECK(rushingPast > 3);
  CHECK(machines > 0);
  CHECK(skies > 0);
  // In a pause the picture stands, and is sharp.
  Run(game, 1);
  Run(game, 2, {Control::BACK});
  REQUIRE(race().CurrentPhase() == RaceScreen::Phase::PAUSE);
  CHECK(!pictures.Draw(game, 1.0f).rush);
}

TEST_CASE("nothing moves in the picture of a pause, and then all goes on") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  Game game(1);
  GoToPractice(game);
  pictures.Prepare(ace::tests::RingCourse());
  game.GiveCourse(ace::tests::RingCourse());
  const auto phase = [&] {
    return std::get<RaceScreen>(game.CurrentScreen()).CurrentPhase();
  };
  // While the doors open, or in the race with sparks on the way.
  const bool isRacing = GENERATE(false, true);
  CAPTURE(isRacing);
  Run(game, 20);
  if (isRacing) {
    while (phase() != RaceScreen::Phase::RACE) {
      Run(game, 1);
    }
    Run(game, 30, {Control::BUTTON, Control::LEFT});
  }
  const auto isSame = [](const Scene& one, const Scene& other) {
    const auto isSameItem = [](const auto& a, const auto& b) {
      return a.mesh == b.mesh && a.texture == b.texture &&
             a.placement.position == b.placement.position &&
             a.placement.orientation == b.placement.orientation &&
             a.placement.scale == b.placement.scale &&
             a.look.moveU == b.look.moveU && a.look.moveV == b.look.moveV &&
             a.look.scaleU == b.look.scaleU && a.look.scaleV == b.look.scaleV;
    };
    return one.camera.position == other.camera.position &&
           one.camera.orientation == other.camera.orientation &&
           std::ranges::equal(one.items, other.items, isSameItem) &&
           std::ranges::equal(one.front, other.front, isSameItem);
  };
  const Scene last = pictures.Draw(game, 1.0f);
  REQUIRE(last.items.size() > 10);
  REQUIRE(last.front.empty() == isRacing);
  Run(game, 1, {Control::PAUSE});
  REQUIRE(phase() == RaceScreen::Phase::PAUSE);
  for (const int ticks : {0, 1, 40}) {
    Run(game, ticks);
    for (const float part : {0.0f, 0.4f, 1.0f}) {
      const Scene paused = pictures.Draw(game, part);
      CHECK(isSame(paused, last));
      // The doors would hide what the pause asks.
      CHECK(paused.areFlatsOverFront);
    }
  }
  // No step back as it goes on.
  Run(game, 1, {Control::BUTTON});
  REQUIRE(phase() != RaceScreen::Phase::PAUSE);
  CHECK(isSame(pictures.Draw(game, 0.0f), last));
  CHECK(!isSame(pictures.Draw(game, 1.0f), last));
}

TEST_CASE("another graphics setting dresses the same course anew") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  const auto raceWith = [&](const ace::game::SaveData& save) {
    // The same numbers, so the same tints and searchlights.
    Game game(1, {}, save);
    GoToPractice(game);
    game.GiveCourse(ace::tests::RingCourse());
    return game;
  };
  pictures.Prepare(ace::tests::RingCourse());
  const Game legacy = raceWith(WithLegacyShadows());
  CHECK(pictures.Dress(legacy));
  CHECK_FALSE(pictures.Dress(legacy));
  CHECK_FALSE(pictures.Draw(legacy, 1.0f).shadows.has_value());
  const Game machines = raceWith({});
  CHECK(pictures.Dress(machines));
  CHECK(pictures.Draw(machines, 1.0f).shadows.has_value());
}

TEST_CASE("every screen has the picture of its kind") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  Game game(1);
  const auto run = [&](int ticks, const ControlSet& held = {}) {
    for (int i = 0; i < ticks; ++i) {
      game.Advance(held);
      if (game.NeededCourse()) {
        pictures.Prepare(ace::tests::StraightCourse());
        game.GiveCourse(ace::tests::StraightCourse());
      }
    }
  };
  // What a screen shows, the halves of its doors included.
  const auto count = [&] {
    const Scene scene = pictures.Draw(game, 0.5f);
    return scene.items.size() + scene.front.size();
  };

  // Before its first tick a screen shows its shut doors.
  CHECK(count() == 2);
  run(1);
  REQUIRE(std::holds_alternative<OpeningScreen>(game.CurrentScreen()));
  // The ground and the doors.
  CHECK(count() == 3);
  run(1403);
  REQUIRE(std::holds_alternative<MenuScreen>(game.CurrentScreen()));
  // Background, disc and title, and the doors, which are still opening.
  CHECK(count() == 5);
  // Left alone, the title goes to the course demo.
  run(400);
  REQUIRE(std::holds_alternative<CourseDemoScreen>(game.CurrentScreen()));
  // The ground and the sky behind the doors, and then alone.
  CHECK(count() == 4);
  run(100);
  CHECK(count() == 2);
  run(900);
  // The course has come.
  CHECK(count() > 2);
  run(800);
  // In the tunnel: the sign, and then the doors. One sees no farther into it
  // than in the original, whose tunnel ends somewhere.
  CHECK(count() == 2);
  CHECK(pictures.Draw(game, 0.5f).camera.far == 20'000.0f);
  run(180);
  CHECK(count() == 4);
  while (!std::holds_alternative<MenuScreen>(game.CurrentScreen())) {
    run(1);
  }
  for (const Script menu = ThroughMenu({});
       const ControlSet& held : menu.Ticks()) {
    run(1, held);
  }
  run(62);
  for (int course = 1; course <= 6; ++course) {
    REQUIRE(std::get<RaceScreen>(game.CurrentScreen()).IsFlyingBy());
    CHECK(pictures.Dress(game));
    CHECK_FALSE(pictures.Dress(game));
    CHECK_FALSE(pictures.Draw(game, 0.5f).items.empty());
    // To the finish out of the others' way, then through the results.
    const auto race = [&] {
      return std::get<RaceScreen>(game.CurrentScreen()).CurrentPhase();
    };
    for (int tick = 0; race() != RaceScreen::Phase::RESULTS; ++tick) {
      REQUIRE(tick < 2000);
      run(1,
          ace::tests::KeepToSide(
              std::get<RaceScreen>(game.CurrentScreen()).PlayersCar().State()));
    }
    for (int tick = 0;
         std::holds_alternative<RaceScreen>(game.CurrentScreen()) &&
         game.Setup().course.course == course - 1;
         ++tick) {
      REQUIRE(tick < 1000);
      run(1, {Control::BUTTON});
      run(1);
    }
  }
  REQUIRE(std::holds_alternative<ClosingScreen>(game.CurrentScreen()));
  run(2);
  // The wheel, and the doors.
  CHECK(count() == 3);
}

TEST_CASE("a race has a map of its course, unless it is switched off") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  // The flat pictures as large as the map, at this many pixels to a unit.
  const auto maps = [&](const Game& game, float scale) {
    const Scene scene =
        pictures.Draw(game, 1.0f, {.scale = {.across = scale, .down = scale}});
    return std::ranges::count_if(
        scene.flats, [&](const ace::render::FlatItem& item) {
          return item.from.right == ace::app::RaceMap::SIDE * scale &&
                 item.from.bottom == ace::app::RaceMap::SIDE * scale;
        });
  };
  for (const bool isOn : {true, false}) {
    CAPTURE(isOn);
    ace::game::SaveData save;
    save.options.showsMap = isOn;
    Game game(1, {}, save);
    GoToPractice(game);
    pictures.Prepare(ace::tests::StraightCourse());
    game.GiveCourse(ace::tests::StraightCourse());
    const auto& race = std::get<RaceScreen>(game.CurrentScreen());
    Run(game, 10);
    REQUIRE(race.IsFlyingBy());
    CHECK(maps(game, 1.0f) == 0);
    while (race.IsFlyingBy()) {
      Run(game, 1);
    }
    CHECK(maps(game, 1.0f) == (isOn ? 1 : 0));
    // In a larger window it is drawn anew.
    CHECK(maps(game, 2.0f) == (isOn ? 1 : 0));
  }
}

TEST_CASE("the map is gone in a pause, and back where it was after it") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  Game game(1);
  GoToPractice(game);
  pictures.Prepare(ace::tests::StraightCourse());
  game.GiveCourse(ace::tests::StraightCourse());
  const auto& race = std::get<RaceScreen>(game.CurrentScreen());
  // The one flat picture that is as large as the map, if there is one.
  const auto place = [&](const PictureFrame& frame) {
    std::optional<ace::render::Rectangle> found;
    for (const auto& item : pictures.Draw(game, 1.0f, frame).flats) {
      if (item.from.right == ace::app::RaceMap::SIDE &&
          item.from.bottom == ace::app::RaceMap::SIDE) {
        found = item.to;
      }
    }
    return found;
  };
  constexpr ace::render::Rectangle PUSH{
      .left = 540.0f,
      .top = 340.0f,
      .right = 640.0f,
      .bottom = 440.0f,
  };
  const PictureFrame driving{.room = {0.0f, 640.0f, {PUSH}}};
  while (race.IsFlyingBy()) {
    Run(game, 1);
  }
  const auto beside = place(driving);
  REQUIRE(beside.has_value());
  CHECK(beside.value_or(ace::render::Rectangle{}).right == 520.0f);
  Run(game, 2, {Control::BACK});
  REQUIRE(race.CurrentPhase() == RaceScreen::Phase::PAUSE);
  // A phone's buttons go away with it, a gamepad's player has none.
  CHECK(!place({}));
  CHECK(!place(driving));
  Run(game, 1);
  Run(game, 2, {Control::BACK});
  REQUIRE(race.CurrentPhase() == RaceScreen::Phase::RACE);
  CHECK(place(driving) == beside);
  // On again without a button, as with a gamepad.
  CHECK(place({}).value_or(ace::render::Rectangle{}).right == 620.0f);
}

TEST_CASE("the smoothing can be switched off") {
  using ace::app::SmoothingOf;
  using ace::render::Smoothing;
  CHECK(SmoothingOf({}) == Smoothing{.samples = 2, .isSmoothFarAway = true});
  CHECK(SmoothingOf({.smoothing = 2}) ==
        Smoothing{.samples = 4, .isSmoothFarAway = true});
  // As the original, with its own textures. The enlarged ones would flicker far
  // more than those.
  CHECK(SmoothingOf({.smoothing = 0, .enlargedTextures = false}) ==
        Smoothing{.samples = 1, .isSmoothFarAway = false});
  CHECK(SmoothingOf({.smoothing = 0}) ==
        Smoothing{.samples = 1, .isSmoothFarAway = true});
}

TEST_CASE("every race puts its own tints and searchlights on the course") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  Game game(1);
  GoToPractice(game);
  const ace::game::Course course = ace::tests::WideRing();
  pictures.Prepare(course);
  game.GiveCourse(course);
  const auto& race = std::get<RaceScreen>(game.CurrentScreen());
  const ace::game::CourseDressing dressing = race.Dressing();
  CHECK(pictures.Dress(game));
  CHECK_FALSE(pictures.Dress(game));
  // One searchlight fewer than the ring has segments, each near enough
  // drawn.
  CHECK(dressing.searchlights.size() == course.segments.size() - 2);
  const Scene scene = pictures.Draw(game, 1.0f);
  const std::ptrdiff_t lights = std::ranges::count_if(
      scene.items, [](const auto& item) { return item.look.tint.red == 0.3f; });
  CHECK(lights > 0);
  CHECK(lights <= std::ssize(dressing.searchlights));

  // The next race picks again: this one is left after its fly-by.
  while (race.IsFlyingBy()) {
    Run(game, 1);
  }
  Run(game, 1, {Control::BACK});
  Run(game, 1, {Control::RIGHT});
  Run(game, 1);
  Run(game, 1, {Control::BUTTON});
  Run(game, 200);
  REQUIRE(std::holds_alternative<ace::game::MenuScreen>(game.CurrentScreen()));
  // The same course again, which the game still has.
  Play(game,
       ThroughMenu({.mode = Choice::PRACTICE}, game.Picked(), game.Saved()));
  Run(game, 70);
  REQUIRE(std::holds_alternative<RaceScreen>(game.CurrentScreen()));
  CHECK(std::get<RaceScreen>(game.CurrentScreen()).Dressing() != dressing);
  CHECK(pictures.Dress(game));
}

TEST_CASE("every screen begins behind shut doors, also before its first tick") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  Game game(1);
  std::set<std::size_t> seen;
  std::size_t last = game.CurrentScreen().index();
  const auto look = [&] {
    const Scene scene = pictures.Draw(game, 0.0f);
    REQUIRE(scene.front.size() == 2);
    // Both halves stand right in front of the camera.
    for (const auto& half : scene.front) {
      CHECK(Length(half.placement.position - scene.camera.position) < 51.0f);
    }
    seen.insert(game.CurrentScreen().index());
  };
  look();
  const auto run = [&](const ControlSet& held) {
    game.Advance(held);
    if (game.NeededCourse()) {
      pictures.Prepare(ace::tests::StraightCourse());
      game.GiveCourse(ace::tests::StraightCourse());
    }
    if (game.CurrentScreen().index() != last) {
      last = game.CurrentScreen().index();
      look();
    }
  };
  // Opening, title, course demo, title again, and a race.
  while (!std::holds_alternative<CourseDemoScreen>(game.CurrentScreen())) {
    run({});
  }
  while (!std::holds_alternative<MenuScreen>(game.CurrentScreen())) {
    run({});
  }
  const Script menu = ThroughMenu({});
  for (const ControlSet& held : menu.Ticks()) {
    run(held);
  }
  for (int tick = 0; tick < 70; ++tick) {
    run({});
  }
  CHECK(seen.size() == 4);
  CHECK(ace::game::ClosingScreen(ace::game::Rank::A).DoorsAhead().AreShown());
}

TEST_CASE("the textures chosen in the settings are there at once") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  std::filesystem::create_directories(data.Path() / "enlarged");
  const auto write = [&data](const char* folder, std::uint32_t times) {
    ace::assets::WriteFile(data.Path() / folder / "sky1.bmp",
                           ace::tests::PlainBitmap(8 * times, 8 * times, 90));
  };
  write("textures", 1);
  write("enlarged", 4);
  const bool startsNew = GENERATE(true, false);
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont(), startsNew);
  // How wide the sky's texture is in a race with these.
  const auto skyWidth = [&](bool isNew) {
    ace::game::SaveData save = WithLegacyShadows();
    save.options.graphics.enlargedTextures = isNew;
    Game game(1, {}, save);
    GoToPractice(game);
    pictures.Prepare(ace::tests::RingCourse());
    game.GiveCourse(ace::tests::RingCourse());
    Run(game, 10);
    const Scene scene = pictures.Draw(game, 1.0f);
    float widest = 0.0f;
    for (const auto& item : scene.items) {
      widest = std::max(widest,
                        item.texture == nullptr ? 0.0f : item.texture->Width());
    }
    return widest;
  };
  CHECK(skyWidth(true) == 32.0f);
  CHECK(skyWidth(false) == 8.0f);
  CHECK(skyWidth(true) == 32.0f);
}

TEST_CASE("a change of the textures is no game time") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  const auto withLook = [](bool isNew) {
    ace::game::SaveData save;
    save.options.graphics.enlargedTextures = isNew;
    return Game(1, {}, save);
  };
  // Bringing the others' models over takes a moment, on any screen.
  CHECK_FALSE(pictures.Dress(withLook(true)));
  CHECK(pictures.Dress(withLook(false)));
  CHECK_FALSE(pictures.Dress(withLook(false)));
  CHECK(pictures.Dress(withLook(true)));
}
