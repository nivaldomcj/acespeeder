#include "app/TouchButtons.hpp"
#include "game/GamePlayer.hpp"
#include "game/MadeCourse.hpp"
#include "platform/Fingers.hpp"
#include "render/TestGpu.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <variant>

using ace::app::HasWayBack;
using ace::app::TouchButtons;
using ace::app::TouchUseOf;
using ace::game::Control;
using ace::game::ControlSet;
using ace::game::Game;
using ace::game::MenuScreen;
using ace::game::RaceMode;
using ace::game::RaceScreen;
using ace::platform::Touches;
using ace::platform::TouchLayout;
using ace::render::Scene;
using ace::tests::Fingers;
using ace::tests::PHONE;
using ace::tests::PICTURE;

namespace {

  constexpr SDL_FingerID LEFT_THUMB = 1;
  constexpr SDL_FingerID RIGHT_THUMB = 2;

  // A game that only fingers play.
  class TouchedGame {
  public:
    TouchedGame() : game(1), touches(PICTURE, true), fingers(touches) {}

    void Tick(int count = 1) {
      for (int i = 0; i < count; ++i) {
        game.Advance(touches.TakeControls(TouchUseOf(game)));
        if (game.NeededCourse()) {
          game.GiveCourse(ace::tests::StraightCourse());
        }
      }
    }

    // Goes on from a page of the menu, and waits for the next.
    void TapPage() {
      constexpr int PAGE = 45;
      fingers.Tap();
      Tick(PAGE);
    }

    // Until a race is in this phase.
    void WaitFor(RaceScreen::Phase phase) {
      constexpr int LONGEST = 600;
      for (int i = 0; i < LONGEST; ++i) {
        const auto* const race = std::get_if<RaceScreen>(&game.CurrentScreen());
        if (race != nullptr && race->CurrentPhase() == phase) {
          return;
        }
        Tick();
      }
      FAIL("the race never came there");
    }

    [[nodiscard]] const RaceScreen& Race() const {
      return std::get<RaceScreen>(game.CurrentScreen());
    }

    [[nodiscard]] bool IsInMenu() const {
      return std::holds_alternative<MenuScreen>(game.CurrentScreen());
    }

    Game game;
    Touches touches;
    Fingers fingers;
  };

  // Through the opening and the menu to a race in Practice.
  void GoToPractice(TouchedGame& played) {
    constexpr int PATIENCE = 400;
    // Into the opening's last part, and then into the menu.
    for (int i = 0; i < PATIENCE && !played.IsInMenu(); ++i) {
      played.fingers.Tap();
      played.Tick(5);
    }
    REQUIRE(played.IsInMenu());
    played.Tick(60);
    played.TapPage();
    played.fingers.Flick(90, 0);
    played.Tick(15);
    CHECK(std::get<MenuScreen>(played.game.CurrentScreen()).Chosen() ==
          MenuScreen::Choice::PRACTICE);
    // The mode, the machine, the stage and the course.
    for (int page = 0; page < 4; ++page) {
      played.TapPage();
    }
    played.WaitFor(RaceScreen::Phase::FLY_BY);
    CHECK(played.game.Setup().mode == RaceMode::PRACTICE);
  }

}  // namespace

TEST_CASE("a race is played from the title to its results by touch alone") {
  TouchedGame played;
  GoToPractice(played);
  const TouchLayout layout = played.touches.Layout();

  // The thumbs can be there before the race starts.
  played.fingers.DownOn(RIGHT_THUMB, layout.push);
  played.WaitFor(RaceScreen::Phase::RACE);
  constexpr int LONGEST = 3000;
  ace::tests::SideLane lane;
  for (int tick = 0; played.Race().CurrentPhase() == RaceScreen::Phase::RACE;
       ++tick) {
    REQUIRE(tick < LONGEST);
    const ControlSet wanted = lane.Next(played.Race().PlayersCar().State());
    const bool isLeft = wanted.Has(Control::LEFT);
    if (isLeft || wanted.Has(Control::RIGHT)) {
      played.fingers.DownOn(LEFT_THUMB,
                            isLeft ? layout.steerLeft : layout.steerRight);
    }
    played.Tick();
    played.fingers.UpOn(LEFT_THUMB, layout.steerLeft);
  }
  REQUIRE(played.Race().CurrentPhase() == RaceScreen::Phase::RESULTS);

  // The thumb that still pushes skips nothing; taps do.
  played.Tick(100);
  played.fingers.UpOn(RIGHT_THUMB, layout.push);
  played.Tick(100);
  REQUIRE(played.Race().CurrentPhase() == RaceScreen::Phase::RESULTS);
  for (int i = 0; i < 100 && !played.IsInMenu(); ++i) {
    played.fingers.Tap();
    played.Tick(20);
  }
  CHECK(played.IsInMenu());
  CHECK(played.game.Saved().records.at(0).raceTime < 900.0);
  // The question was answered with yes, which is chosen at first.
  CHECK(played.game.KeptReplayCount() == 1);
}

TEST_CASE("there is a way back from everywhere but the start") {
  TouchedGame played;
  CHECK(!HasWayBack(played.game));
  while (!played.IsInMenu()) {
    played.Tick();
  }
  // The title comes when its doors are open.
  CHECK(!HasWayBack(played.game));
  played.Tick(60);
  CHECK(!HasWayBack(played.game));
  played.TapPage();
  CHECK(HasWayBack(played.game));
  played.TapPage();
  CHECK(HasWayBack(played.game));
  played.TapPage();
  played.TapPage();
  // Also while the doors close, when it does nothing.
  CHECK(HasWayBack(played.game));
  played.WaitFor(RaceScreen::Phase::RACE);
  CHECK(HasWayBack(played.game));
}

TEST_CASE("a race is paused and looked at from elsewhere by touch") {
  TouchedGame played;
  GoToPractice(played);
  const TouchLayout layout = played.touches.Layout();
  CHECK(!TouchUseOf(played.game).canPause);
  played.WaitFor(RaceScreen::Phase::RACE);
  CHECK(TouchUseOf(played.game).canPause);

  // The four views in turn, from the second.
  for (const int view : {2, 3, 0, 1}) {
    played.fingers.DownOn(LEFT_THUMB, layout.cornerLeft);
    played.fingers.UpOn(LEFT_THUMB, layout.cornerLeft);
    played.Tick(2);
    CHECK(played.Race().PickedView() == view);
  }

  const auto pause = [&] {
    played.fingers.DownOn(RIGHT_THUMB, layout.cornerRight);
    played.Tick();
    played.fingers.UpOn(RIGHT_THUMB, layout.cornerRight);
    played.Tick(10);
    CHECK(played.Race().CurrentPhase() == RaceScreen::Phase::PAUSE);
  };
  pause();
  played.fingers.Tap();
  played.Tick(3);
  CHECK(played.Race().CurrentPhase() == RaceScreen::Phase::RACE);
  // And out, by the other choice.
  pause();
  played.fingers.Flick(-70, 0);
  played.Tick(3);
  played.fingers.Tap();
  played.Tick();
  CHECK(played.Race().CurrentPhase() == RaceScreen::Phase::LEAVING);
  constexpr int DOORS = 200;
  for (int tick = 0; tick < DOORS && !played.IsInMenu(); ++tick) {
    played.Tick();
  }
  CHECK(played.IsInMenu());
}

TEST_CASE("the buttons of each screen are put on top of its scene") {
  const ace::tests::TestGpu gpu;
  TouchButtons buttons(gpu.Get());
  Touches touches(PICTURE, true);
  Fingers fingers(touches);
  constexpr float SCALE = 3.0f;
  const auto count = [&](const Touches::Use& use) {
    static_cast<void>(touches.TakeControls(use));
    Scene scene;
    buttons.AddTo(scene, touches, SCALE);
    for (const ace::render::FlatItem& item : scene.top) {
      CHECK(item.texture != nullptr);
      CHECK(item.to.left >= 0.0f);
      CHECK(item.to.right <= PHONE.width * SCALE);
      CHECK(item.to.bottom <= PHONE.height * SCALE);
    }
    return scene.top.size();
  };
  CHECK(count({}) == 0);
  CHECK(count({.goesBack = true}) == 1);
  CHECK(count({.isDriving = true}) == 4);
  CHECK(count({.isDriving = true, .canPause = true}) == 5);

  // Larger than the picture's own place on the screen: beside it.
  Scene scene;
  static_cast<void>(touches.TakeControls({.isDriving = true}));
  buttons.AddTo(scene, touches, SCALE);
  scene.aspect = PICTURE;
  const auto width = static_cast<std::uint32_t>(PHONE.width * SCALE);
  const auto height = static_cast<std::uint32_t>(PHONE.height * SCALE);
  const ace::assets::Picture picture =
      ace::render::PictureRenderer(gpu.Get()).Draw(scene, width, height);
  const auto brightest = [&](const ace::platform::ButtonPlace& place) {
    int most = 0;
    for (int percent = 10; percent < 90; ++percent) {
      const float part = static_cast<float>(percent) / 100.0f;
      const auto x =
          static_cast<std::size_t>((place.left + part * place.size) * SCALE);
      const auto y =
          static_cast<std::size_t>((place.top + place.size / 2) * SCALE);
      most = std::max<int>(most, picture.pixels.at((y * width + x) * 4));
    }
    return most;
  };
  CHECK(brightest(touches.Layout().steerLeft) > 150);
  CHECK(brightest(touches.Layout().push) > 150);
  // Nothing where no button is.
  CHECK(brightest({.left = 400, .top = 100, .size = 60}) == 0);

  // Not while a gamepad or the keyboard is used.
  SDL_Event key{};
  key.type = SDL_EVENT_KEY_DOWN;
  touches.HandleEvent(key);
  CHECK(count({.isDriving = true}) == 0);
}
