#include "app/ScreenPictures.hpp"
#include "game/GamePlayer.hpp"
#include "game/MadeCourse.hpp"
#include "render/MadeData.hpp"
#include "render/TestGpu.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

using ace::app::ScreenName;
using ace::app::ScreenPictures;
using ace::game::Control;
using ace::game::ControlSet;
using ace::game::CourseDemoScreen;
using ace::game::CourseNumber;
using ace::game::Game;
using ace::game::MenuScreen;
using ace::game::RaceScreen;
using ace::render::Scene;
using ace::tests::MadeData;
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

TEST_CASE("the window's title names the screen and the choice") {
  // Course 1-2 has a replay.
  Game game(1, ace::game::CourseSet{}.set(1));
  CHECK(ScreenName(game) == "Opening, 46 s left (Enter skips)");
  // Skipped: only its last 210 ticks are left.
  Run(game, 100);
  Run(game, 1, {Control::BUTTON});
  CHECK(ScreenName(game) == "Opening, 7 s left (Enter skips)");
  Run(game, 280);
  CHECK(ScreenName(game) == "Title (press Enter)");
  const auto press = [&game](Control control) {
    Run(game, 1, {control});
    Run(game, 50);
  };
  press(Control::BUTTON);
  CHECK(ScreenName(game) == "Menu: Racing");
  press(Control::BUTTON);
  press(Control::RIGHT);
  CHECK(ScreenName(game) == "Racing: machine 2");
  press(Control::BUTTON);
  CHECK(ScreenName(game) == "Racing: stage 1, rank -");
  press(Control::RIGHT);
  CHECK(ScreenName(game) == "Racing: stage 2, rank - (needs stage 1 ranked)");
  press(Control::BACK);
  press(Control::BACK);
  press(Control::RIGHT);
  press(Control::RIGHT);
  CHECK(ScreenName(game) == "Menu: Replay");
  press(Control::BUTTON);
  press(Control::BUTTON);
  CHECK(ScreenName(game) == "Replay: course 1-1 (no replay)");
  press(Control::RIGHT);
  CHECK(ScreenName(game) == "Replay: course 1-2");
  press(Control::BACK);
  press(Control::BACK);
  press(Control::RIGHT);
  press(Control::BUTTON);
  CHECK(ScreenName(game) == "Setting: sound: music and effects");
  press(Control::RIGHT);
  CHECK(ScreenName(game) == "Setting: sound: music");
  press(Control::DOWN);
  press(Control::RIGHT);
  CHECK(ScreenName(game) == "Setting: graphics: sky, objects");
  press(Control::DOWN);
  CHECK(ScreenName(game) == "Setting: screen: 640 x 480");
  press(Control::RIGHT);
  CHECK(ScreenName(game) ==
        "Setting: screen: 800 x 600 from the next start on");
  press(Control::BACK);
  press(Control::RIGHT);
  press(Control::BUTTON);
  CHECK(ScreenName(game) == "Exit");
}

namespace {

  // The game's data with every model a screen shows.
  MadeData AllModels() {
    std::vector<std::string> names{
        "sky1.x",    "ground1.x",  "title.x", "titbar.x", "backfire.x",
        "search.x",  "menuback.x", "stage.x", "board.x",  "box.x",
        "tt.x",      "nn.x",       "gro.x",   "pro.x",    "tunnel.x",
        "endroll.x", "doora.x",    "doorb.x",
    };
    for (int number = 1; number <= 8; ++number) {
      names.push_back(std::format("machine{}.x", number));
      names.push_back(std::format("shadow{}.x", number));
      names.push_back(std::format("board{}.x", number));
    }
    return MadeData(names);
  }

  // How many things a scene shows at this place.
  long ItemsAt(const Scene& scene, const ace::math::Vector3& position) {
    return std::ranges::count_if(scene.items, [&](const auto& item) {
      return item.placement.position == position;
    });
  }

}  // namespace

TEST_CASE("a race shows its course and its machine, from its camera") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path());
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

TEST_CASE("a race shows the others near the camera, not the far ones") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path());
  Game game(1);
  GoToPractice(game);
  // On a ring this wide the others start up to a quarter of it ahead.
  pictures.Prepare(ace::tests::WideRing());
  game.GiveCourse(ace::tests::WideRing());
  // Until the camera has come down to the player's car.
  Run(game, 100);

  const auto& race = std::get<RaceScreen>(game.CurrentScreen());
  const Scene scene = pictures.Draw(game, 0.5f);
  int near = 0;
  for (int car = 1; car < ace::game::CARS; ++car) {
    // Where it is and where the camera is, not where they are drawn.
    const auto& place =
        race.Cars().at(static_cast<std::size_t>(car)).State().pose.position;
    const bool isNear = Length(place - race.Camera().Now().position) < 4000.0f;
    near += isNear ? 1 : 0;
    // Without a shadow.
    INFO("car " << car);
    CHECK(ItemsAt(scene, race.PictureOf(car, 0.5f).machine.position) ==
          (isNear ? 1 : 0));
  }
  CHECK(near > 0);
  CHECK(near < ace::game::CARS - 1);
}

TEST_CASE("every screen has the picture and the name of its kind") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path());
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
  const auto count = [&] { return pictures.Draw(game, 0.5f).items.size(); };

  // Before its first tick a screen shows its shut doors.
  CHECK(count() == 2);
  run(1);
  CHECK(ScreenName(game) == "Opening, 46 s left (Enter skips)");
  // The ground and the doors.
  CHECK(count() == 3);
  run(1403);
  CHECK(ScreenName(game) == "Title (press Enter)");
  // Background, disc and title, and the doors, which are still opening.
  CHECK(count() == 5);
  // Left alone, the title goes to the course demo.
  run(400);
  CHECK(ScreenName(game) == "Course demo: course 1-1");
  // The ground and the sky behind the doors, and then alone.
  CHECK(count() == 4);
  run(100);
  CHECK(count() == 2);
  run(900);
  // The course has come.
  CHECK(count() > 2);
  run(800);
  // In the tunnel: the sign, and then the doors.
  CHECK(count() == 2);
  run(180);
  CHECK(count() == 4);
  while (!std::holds_alternative<MenuScreen>(game.CurrentScreen())) {
    run(1);
  }
  for (const Script menu = ThroughMenu({});
       const ControlSet& held : menu.Ticks()) {
    run(1, held);
  }
  CHECK(ScreenName(game) == "Racing: course 1-1");
  run(62);
  for (int course = 1; course <= 6; ++course) {
    CHECK(ScreenName(game) ==
          std::format("Racing: course 1-{} - fly-by", course));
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
  const std::string closing = ScreenName(game);
  CHECK(closing.starts_with("Closing sequence, rank "));
  CHECK(closing.ends_with(", 54 s left"));
  run(2);
  // The wheel, and the doors.
  CHECK(count() == 3);
}

TEST_CASE("every race puts its own tints and searchlights on the course") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path());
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
  const long lights = std::ranges::count_if(
      scene.items, [](const auto& item) { return item.look.tint.red == 0.3f; });
  CHECK(lights > 0);
  CHECK(lights <= static_cast<long>(dressing.searchlights.size()));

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
  Play(game, ThroughMenu({.mode = Choice::PRACTICE}));
  Run(game, 70);
  REQUIRE(std::holds_alternative<RaceScreen>(game.CurrentScreen()));
  CHECK(std::get<RaceScreen>(game.CurrentScreen()).Dressing() != dressing);
  CHECK(pictures.Dress(game));
}

TEST_CASE("the window's title tells how a race goes") {
  Game game(1);
  GoToPractice(game, 5);
  game.GiveCourse(ace::tests::StraightCourse());
  const auto& race = std::get<RaceScreen>(game.CurrentScreen());
  while (race.IsFlyingBy()) {
    Run(game, 1);
  }
  Run(game, 1, {Control::BUTTON});
  CHECK(ScreenName(game) ==
        "Practice: course 1-6 - lap 1/1, place 8/8, 89\"96 left, power 100");
  Run(game, 1, {Control::BACK});
  CHECK(ScreenName(game) ==
        "Practice: course 1-6 - Pause: <<Continue Game>> Return Menu");
  Run(game, 1, {Control::RIGHT});
  CHECK(ScreenName(game).ends_with("Pause: Continue Game <<Return Menu>>"));
  Run(game, 1, {Control::LEFT});
  Run(game, 1, {Control::BACK});
  // On to the finish, out of the others' way.
  ace::tests::SideLane lane;
  while (race.CurrentPhase() == RaceScreen::Phase::RACE) {
    Run(game, 1, lane.Next(race.PlayersCar().State()));
  }
  const std::string goal = ScreenName(game);
  INFO(goal);
  CHECK(goal.starts_with("Practice: course 1-6 - Goal! time "));
  CHECK(goal.find("(best!), best lap ") != std::string::npos);
  Run(game, 152);
  CHECK(ScreenName(game).find("Result: time ") != std::string::npos);
  Run(game, 10);
  Run(game, 1, {Control::BUTTON});
  CHECK(ScreenName(game).ends_with(
      "Save the replay data? <<Save Replay>> Don't Save"));
}

TEST_CASE("every screen begins behind shut doors, also before its first tick") {
  const TestGpu gpu;
  const MadeData data = AllModels();
  ScreenPictures pictures(gpu.Get(), data.Path());
  Game game(1);
  std::set<std::size_t> seen;
  std::size_t last = game.CurrentScreen().index();
  const auto look = [&] {
    const Scene scene = pictures.Draw(game, 0.0f);
    REQUIRE(scene.items.size() >= 2);
    // Both halves stand right in front of the camera.
    for (const auto& half :
         scene.items | std::views::reverse | std::views::take(2)) {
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
