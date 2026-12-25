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
  Game game(1);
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
  Game game(1);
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
    const auto place = race.PictureOf(car, 1.0f).machine.position;
    const auto machine =
        std::ranges::find_if(scene.items, [&](const auto& item) {
          return item.placement.position == place && item.look.mirror;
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
    ace::tests::SideLane lane;
    const auto race = [&] {
      return std::get<RaceScreen>(game.CurrentScreen()).CurrentPhase();
    };
    for (int tick = 0; race() != RaceScreen::Phase::RESULTS; ++tick) {
      REQUIRE(tick < 2000);
      run(1,
          lane.Next(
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
  // As the original.
  CHECK(SmoothingOf({.smoothing = 0}) ==
        Smoothing{.samples = 1, .isSmoothFarAway = false});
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

TEST_CASE("the look chosen in the settings picks the textures at once") {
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
  // How wide the sky's texture is in a race with this look.
  const auto skyWidth = [&](bool isNew) {
    ace::game::SaveData save;
    save.options.newLook = isNew;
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

TEST_CASE("a change of the look is no game time") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path(), GameText(MadeTexts()),
                          MadeGameFont());
  const auto withLook = [](bool isNew) {
    ace::game::SaveData save;
    save.options.newLook = isNew;
    return Game(1, {}, save);
  };
  // Bringing the other look's models over takes a moment, on any screen.
  CHECK_FALSE(pictures.Dress(withLook(true)));
  CHECK(pictures.Dress(withLook(false)));
  CHECK_FALSE(pictures.Dress(withLook(false)));
  CHECK(pictures.Dress(withLook(true)));
}
