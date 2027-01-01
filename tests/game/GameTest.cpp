#include "game/Game.hpp"
#include "game/GamePlayer.hpp"
#include "game/MadeCourse.hpp"
#include "game/car/Machines.hpp"
#include "game/player/Quality.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

using ace::game::ClosingScreen;
using ace::game::Control;
using ace::game::ControlSet;
using ace::game::CourseDemoScreen;
using ace::game::CourseNumber;
using ace::game::CourseSet;
using ace::game::ExitScreen;
using ace::game::Game;
using ace::game::MenuScreen;
using ace::game::OpeningScreen;
using ace::game::RaceMode;
using ace::game::RaceScreen;
using ace::game::RaceSetup;
using ace::game::Rank;
using ace::game::Replay;
using ace::game::SaveData;
using ace::game::Sound;
using ace::game::Tune;
using ace::tests::Script;
using ace::tests::ThroughMenu;
using Choice = ace::game::MenuScreen::Choice;

namespace {

  // Plays a game on made-up straights and remembers which ones it asked
  // for.
  class Player {
  public:
    explicit Player(const CourseSet& replays = CourseSet{}.set(),
                    const RaceSetup& picked = {}, const SaveData& save = {},
                    int stages = ace::game::STAGES)
        : stages(stages), game(7, replays, save, picked, stages) {}

    void Tick(const ControlSet& held = {}) {
      game.Advance(held);
      if (const auto number = game.NeededReplay()) {
        // Nothing else is asked for until it comes.
        CHECK(!game.NeededCourse().has_value());
        askedReplays.push_back(*number);
        game.GiveReplay(replay);
      }
      if (const auto number = game.NeededCourse()) {
        asked.push_back(*number);
        game.GiveCourse(ace::tests::StraightCourse());
      }
    }

    void Press(Control control) {
      Tick({control});
      Tick();
    }

    template <typename Screen>
    [[nodiscard]] bool IsOn() const {
      return std::holds_alternative<Screen>(game.CurrentScreen());
    }

    // Leaves the controls alone until this screen comes.
    template <typename Screen>
    void WaitFor() {
      constexpr int LONGEST = 5000;
      for (int i = 0; !IsOn<Screen>(); ++i) {
        REQUIRE(i < LONGEST);
        Tick();
      }
    }

    // Waits for the menu and goes through it, as far as it lets one.
    void Choose(Choice mode, int course = 0, int machine = 0) {
      WaitFor<MenuScreen>();
      const Script script = ThroughMenu(
          {
              .mode = mode,
              .machine = machine,
              .course = CourseNumber::At(course),
          },
          game.Picked(), game.Saved(), stages);
      for (const ControlSet& held : script.Ticks()) {
        Tick(held);
      }
    }

    void StartRace(Choice mode, int course = 0, int machine = 0) {
      Choose(mode, course, machine);
      WaitFor<RaceScreen>();
    }

    // Waits while the cars drive themselves to the start line.
    void FlyBy() {
      constexpr int LONGEST = 1000;
      for (int tick = 0;
           IsOn<RaceScreen>() &&
           std::get<RaceScreen>(game.CurrentScreen()).IsFlyingBy();
           ++tick) {
        REQUIRE(tick < LONGEST);
        Tick();
      }
    }

    [[nodiscard]] const RaceScreen& Race() const {
      return std::get<RaceScreen>(game.CurrentScreen());
    }

    // Drives the race to its end, straight on.
    void DriveToResults() {
      constexpr int LONGEST = 3000;
      FlyBy();
      for (int tick = 0; Race().CurrentPhase() == RaceScreen::Phase::RACE;
           ++tick) {
        REQUIRE(tick < LONGEST);
        Tick(ace::tests::KeepToSide(Race().PlayersCar().State()));
      }
      REQUIRE(Race().CurrentPhase() == RaceScreen::Phase::RESULTS);
    }

    // The same, and through the results.
    void FinishRace() {
      constexpr int LONGEST = 3000;
      DriveToResults();
      for (int tick = 0; IsOn<RaceScreen>() && !Race().IsFlyingBy(); ++tick) {
        REQUIRE(tick < LONGEST);
        Press(Control::BUTTON);
      }
    }

    // Runs a whole stage of the original in Racing, from the menu on.
    void FinishStage(int stage) {
      StartRace(Choice::RACING, CourseNumber{.stage = stage}.Index());
      for (int course = 0; course < ace::game::COURSES_PER_STAGE; ++course) {
        REQUIRE(IsOn<RaceScreen>());
        FinishRace();
      }
      REQUIRE(IsOn<ClosingScreen>());
    }

    // Stops to one side, out of the others' way, until the time is out.
    void Stop() {
      FlyBy();
      while (IsOn<RaceScreen>() &&
             Race().CurrentPhase() == RaceScreen::Phase::RACE) {
        Tick(ace::tests::KeepToSide(Race().PlayersCar().State(), false));
      }
    }

    // Pauses the race and leaves it.
    void LeaveRace() {
      FlyBy();
      Press(Control::BACK);
      Press(Control::RIGHT);
      Press(Control::BUTTON);
      WaitFor<MenuScreen>();
    }

    [[nodiscard]] const ClosingScreen& Closing() const {
      return std::get<ClosingScreen>(game.CurrentScreen());
    }

    [[nodiscard]] const Game& Played() const {
      return game;
    }

    [[nodiscard]] const std::vector<CourseNumber>& Asked() const {
      return asked;
    }

    [[nodiscard]] const std::vector<CourseNumber>& AskedReplays() const {
      return askedReplays;
    }

    // What the game gets from now on when it asks for a replay.
    void Bring(std::optional<Replay> next) {
      replay = std::move(next);
    }

  private:
    int stages;
    Game game;
    std::vector<CourseNumber> asked;
    std::vector<CourseNumber> askedReplays;
    std::optional<Replay> replay =
        ace::tests::DrivenOn(ace::tests::StraightCourse(), 6);
  };

}  // namespace

TEST_CASE("the game starts with the opening, and the menu follows") {
  Player player;
  CHECK(player.IsOn<OpeningScreen>());
  player.WaitFor<MenuScreen>();
}

TEST_CASE("the game can start with the menu, without the opening") {
  SaveData save;
  save.options.skipsIntro = true;
  Player player(CourseSet{}.set(), {.machine = 2}, save);
  REQUIRE(player.IsOn<MenuScreen>());
  // As it opens after the opening: from its doors on, on the last pick, with
  // its tune.
  Player usual(CourseSet{}.set(), {.machine = 2});
  usual.WaitFor<MenuScreen>();
  const auto& menu = std::get<MenuScreen>(player.Played().CurrentScreen());
  CHECK(menu.CurrentPage() == MenuScreen::Page::INTRO);
  CHECK(menu.Setup() ==
        std::get<MenuScreen>(usual.Played().CurrentScreen()).Setup());
  CHECK(player.Played().Music() == usual.Played().Music());
  CHECK(player.Played().SaveCount() == 0);
}

TEST_CASE("the menu leads out of the game") {
  Player player;
  player.WaitFor<MenuScreen>();
  CHECK_FALSE(player.Played().IsLeaving());
  player.Choose(Choice::EXIT);
  // From the choice on, while the doors shut.
  CHECK(player.IsOn<MenuScreen>());
  CHECK(player.Played().IsLeaving());
  player.WaitFor<ExitScreen>();
  CHECK(player.Played().IsLeaving());
  // There is nothing after it.
  player.Press(Control::BUTTON);
  CHECK(player.IsOn<ExitScreen>());
}

TEST_CASE("who goes to a race isn't leaving the game") {
  Player player;
  player.Choose(Choice::PRACTICE);
  player.Tick();
  CHECK_FALSE(player.Played().IsLeaving());
}

TEST_CASE("the view picked in a race is the next one's too") {
  Player player;
  player.StartRace(Choice::PRACTICE);
  CHECK(player.Race().PickedView() == 1);
  player.FlyBy();
  const int before = player.Played().SaveCount();
  player.Press(Control::VIEW_4);
  CHECK(player.Played().Saved().options.cameraView == 3);
  // The save has nothing new: only the settings have it.
  CHECK(player.Played().SaveCount() == before);
  player.LeaveRace();
  player.StartRace(Choice::PRACTICE, 1);
  CHECK(player.Race().PickedView() == 3);
}

TEST_CASE("a replay leaves the player's view alone") {
  Player player;
  player.StartRace(Choice::REPLAY);
  REQUIRE(player.Played().Setup().mode == ace::game::RaceMode::REPLAY);
  // In its fly-by the keys still pick one, as in the original.
  player.Press(Control::VIEW_4);
  REQUIRE(player.Race().PickedView() == 3);
  CHECK(player.Played().Saved().options.cameraView == 1);
}

TEST_CASE("the settings are saved when their page is left") {
  Player player;
  player.Choose(Choice::SETTINGS);
  const int before = player.Played().SaveCount();
  const auto wait = [&player] {
    for (int i = 0; i < 50; ++i) {
      player.Tick();
    }
  };
  // The graphics, and on their page the quality.
  player.Press(Control::BUTTON);
  wait();
  player.Press(Control::RIGHT);
  wait();
  CHECK(QualityOf(player.Played().Saved().options.graphics) ==
        ace::game::Quality::ULTRA);
  CHECK(player.Played().SaveCount() == before);
  player.Press(Control::BACK);
  wait();
  CHECK(player.Played().SaveCount() == before + 1);
  // And once more when all of them are left.
  player.Press(Control::BACK);
  wait();
  CHECK(player.Played().SaveCount() == before + 2);
  CHECK(player.IsOn<MenuScreen>());
}

TEST_CASE("a deleted saved game starts over, with the same settings") {
  SaveData played;
  played.bestRanks.fill(Rank::A);
  played.Keep(CourseNumber{.stage = 2}, 60.0, 20.0);
  played.attractCourse = 7;
  played.attractMachine = 3;
  played.options.graphics.enlargedTextures = false;
  played.options.graphics.smoothing = 2;
  // The player's own are a setting too.
  played.options.ownGraphics = ace::game::Graphics{.glow = false};
  Player player(CourseSet{}.set(),
                {.course = {.stage = 5, .course = 1}, .machine = 7}, played);
  REQUIRE(player.Played().Saved().HasMachine(7));
  player.Choose(Choice::SETTINGS);
  const int saves = player.Played().SaveCount();
  const auto press = [&player](Control control) {
    player.Press(control);
    for (int i = 0; i < 50; ++i) {
      player.Tick();
    }
  };
  press(Control::UP);
  press(Control::BUTTON);
  CHECK(player.Played().Saved() == played);
  CHECK(player.Played().DeletionCount() == 0);
  press(Control::LEFT);
  press(Control::BUTTON);
  // As a new save, but for the options.
  SaveData fresh;
  fresh.options = played.options;
  CHECK(player.Played().Saved() == fresh);
  CHECK(!player.Played().Saved().HasMachine(4));
  CHECK(!player.Played().Saved().IsOpen(1));
  CHECK(player.Played().Picked() == RaceSetup{});
  // It is to be written at once.
  CHECK(player.Played().DeletionCount() == 1);
  CHECK(player.Played().SaveCount() == saves + 1);
}

TEST_CASE("the game learns which replays a deletion left") {
  Game game(1, CourseSet{}.set(0).set(1));
  game.NoteDeletion(true, CourseSet{}.set(1));
  CHECK(game.Replays() == CourseSet{}.set(1));
}

TEST_CASE("another screen size is taken up at the next start") {
  ace::game::SaveData save;
  save.options.chosenScreenSize = 2;
  const Game game(1, {}, save);
  CHECK(game.Saved().options.screenSize == 2);
}

TEST_CASE("the game knows how its window is now") {
  Game game(1);
  const int before = game.SaveCount();
  constexpr ace::game::WindowSize SIZE{.width = 2560, .height = 1040};
  game.NoteWindow(true, SIZE);
  CHECK(game.Saved().options.fullscreen);
  CHECK(game.Saved().options.ownSize == SIZE);
  game.NoteWindow(false, std::nullopt);
  CHECK(!game.Saved().options.fullscreen);
  CHECK(!game.Saved().options.ownSize);
  // Whoever runs the game keeps that by itself.
  CHECK(game.SaveCount() == before);
}

TEST_CASE("a race waits for its course") {
  Game game(1);
  const auto run = [&](int ticks, const ControlSet& held) {
    for (int i = 0; i < ticks; ++i) {
      game.Advance(held);
    }
  };
  while (!std::holds_alternative<MenuScreen>(game.CurrentScreen())) {
    run(1, {});
  }
  const Script menu = ThroughMenu({});
  for (const ControlSet& held : menu.Ticks()) {
    run(1, held);
  }
  CHECK(!game.NeededCourse().has_value());
  run(100, {});
  CHECK(game.NeededCourse() == CourseNumber{});
  // Time stands still and the menu stays until the course comes.
  const auto before = game.StateFingerprint();
  run(10, {Control::BUTTON});
  CHECK(game.StateFingerprint() == before);
  CHECK(std::holds_alternative<MenuScreen>(game.CurrentScreen()));
  game.GiveCourse(ace::tests::WideRing());
  CHECK(!game.NeededCourse().has_value());
  CHECK(std::holds_alternative<RaceScreen>(game.CurrentScreen()));
}

TEST_CASE("a finished stage has its rank however its last race is left") {
  using Phase = RaceScreen::Phase;
  Player player;
  player.StartRace(Choice::RACING);
  for (int course = 0; course < 5; ++course) {
    player.FinishRace();
  }
  player.DriveToResults();
  const Phase phase = GENERATE(Phase::RESULTS, Phase::CLOSING);
  while (player.Race().CurrentPhase() != phase) {
    player.Press(Control::BUTTON);
  }
  player.Press(Control::PAUSE);
  player.Press(Control::RIGHT);
  player.Press(Control::BUTTON);
  REQUIRE(player.Race().CurrentPhase() == Phase::LEAVING);
  while (player.IsOn<RaceScreen>()) {
    player.Tick();
  }
  REQUIRE(player.IsOn<ClosingScreen>());
  CHECK(player.Played().Saved().bestRanks.front() ==
        player.Closing().StageRank());
  CHECK(player.Played().Saved().IsOpen(1));
  CHECK(player.Played().Saved().RecordOf({.course = 5}).raceTime < 30.0);
}

TEST_CASE("Racing runs a stage's six courses, then the closing sequence") {
  Player player;
  player.StartRace(Choice::RACING);
  CHECK(player.Played().Setup().mode == RaceMode::RACING);
  const int before = player.Played().SaveCount();
  for (int course = 0; course < 6; ++course) {
    REQUIRE(player.IsOn<RaceScreen>());
    CHECK(player.Played().Setup().course == CourseNumber{.course = course});
    player.FinishRace();
    // Each course's time is kept, and the power left goes on.
    const float time = player.Played().Setup().courseTimes.at(
        static_cast<std::size_t>(course));
    CHECK(time > 10.0f);
    CHECK(time < 30.0f);
    CHECK(player.Played().Saved().RecordOf({.course = course}).raceTime < 30.0);
  }
  CHECK(player.Asked().size() == 6);
  REQUIRE(player.IsOn<ClosingScreen>());
  // Every course kept its times, and the stage got its rank: the next one
  // is open.
  // Once for each replay, for each course's times, and for the rank.
  CHECK(player.Played().SaveCount() == before + 13);
  CHECK(player.Played().KeptReplayCount() == 6);
  const Rank rank = player.Closing().StageRank();
  CHECK(rank != Rank::NONE);
  CHECK(player.Played().Saved().bestRanks.front() == rank);
  CHECK(player.Played().Saved().IsOpen(1));
  // Other stages are left, so there are no credits.
  CHECK(!player.Closing().ShowsCredits());
  // It has its own tune, and the rank a sound.
  CHECK(player.Played().Music().value_or(Tune{}).number == Tune::CLOSING);
  int sounds = 0;
  while (player.IsOn<ClosingScreen>()) {
    player.Tick();
    sounds += player.Played().Sounds().Starts(Sound::LAP) ? 1 : 0;
  }
  CHECK(sounds == 1);
  REQUIRE(player.IsOn<MenuScreen>());
  CHECK(player.Played().Music().value_or(Tune{}).number == Tune::MENU);
}

TEST_CASE("the button leads from the rank to the menu") {
  // The rank is fully there by then, and long from gone.
  constexpr int READ = 100;
  // The doors close in fewer.
  constexpr int SOON = 70;
  Player player;
  player.FinishStage(0);
  for (int tick = 0; tick < READ; ++tick) {
    player.Tick();
  }
  REQUIRE(player.IsOn<ClosingScreen>());
  player.Press(Control::BUTTON);
  for (int tick = 0; tick < SOON; ++tick) {
    player.Tick();
  }
  CHECK(player.IsOn<MenuScreen>());
}

TEST_CASE("the last stage left brings the credits, once") {
  // Whichever it is: here the third, as in a save made by hand.
  constexpr int LEFT = 2;
  SaveData save;
  for (int stage = 0; stage < ace::game::STAGES; ++stage) {
    if (stage != LEFT) {
      save.Keep(stage, Rank::F);
    }
  }
  // The opening follows them also for who skips it at the game's start.
  save.options.skipsIntro = GENERATE(false, true);
  Player player(CourseSet{}.set(), {}, save);
  player.FinishStage(LEFT);
  CHECK(player.Closing().ShowsCredits());
  while (player.IsOn<ClosingScreen>()) {
    player.Tick();
  }
  // As in the original, whose opening is silent.
  REQUIRE(player.IsOn<OpeningScreen>());
  CHECK(!player.Played().Music().has_value());

  // The same stage again.
  player.FinishStage(LEFT);
  CHECK(!player.Closing().ShowsCredits());
  while (player.IsOn<ClosingScreen>()) {
    player.Tick();
  }
  CHECK(player.IsOn<MenuScreen>());
}

TEST_CASE("a stage of the remix has four courses, then the closing") {
  Player player(CourseSet{}.set(), {}, ace::tests::AllOpen(),
                ace::game::ALL_STAGES);
  const CourseNumber first{.stage = 7};
  player.StartRace(Choice::RACING, first.Index());
  const int before = player.Played().SaveCount();
  for (int course = 0; course < 4; ++course) {
    REQUIRE(player.IsOn<RaceScreen>());
    const CourseNumber number{.stage = 7, .course = course};
    CHECK(player.Played().Setup().course == number);
    player.FinishRace();
    CHECK(player.Played().Saved().RecordOf(number).raceTime < 30.0);
  }
  REQUIRE(player.IsOn<ClosingScreen>());
  CHECK(!player.Closing().ShowsCredits());
  CHECK(player.Played().SaveCount() == before + 9);
  // All in time: the best, with every retry left.
  CHECK(player.Played().Saved().bestRanks.at(7) == Rank::A);
  // No other stage's rank.
  CHECK(player.Played().Saved().bestRanks.at(1) == Rank::F);
  CHECK(player.Played().Saved().bestRanks.at(8) == Rank::F);
}

TEST_CASE("a finished stage opens its machine") {
  constexpr int FIFTH = 4;
  Player early;
  early.Choose(Choice::PRACTICE, 0, FIFTH);
  CHECK(std::get<MenuScreen>(early.Played().CurrentScreen()).CurrentPage() ==
        MenuScreen::Page::MACHINES);
  Player player;
  player.FinishStage(0);
  player.StartRace(Choice::PRACTICE, 0, FIFTH);
  CHECK(player.Race().MachineOf(0) == FIFTH);
}

TEST_CASE("a last pick on the remix waits while the remix isn't there") {
  const RaceSetup picked{
      .mode = RaceMode::PRACTICE,
      .course = {.stage = 7, .course = 2},
      .machine = 5,
  };
  const auto opensOn = [](const Player& player) {
    return std::get<MenuScreen>(player.Played().CurrentScreen()).Setup();
  };
  Player without(CourseSet{}.set(), picked, ace::tests::AllOpen());
  without.WaitFor<MenuScreen>();
  CHECK(opensOn(without) ==
        RaceSetup{.mode = RaceMode::PRACTICE, .machine = 5});
  // What settings.ini keeps, though nobody picked anything.
  CHECK(without.Played().Picked() == picked);
  Player with(CourseSet{}.set(), picked, ace::tests::AllOpen(),
              ace::game::ALL_STAGES);
  with.WaitFor<MenuScreen>();
  CHECK(opensOn(with) == picked);
}

TEST_CASE("the attract mode comes to the remix's courses, too") {
  const auto comes = [](int stages) {
    Player player({}, {}, {}, stages);
    constexpr int TURNS = 12;
    while (player.Asked().size() < TURNS) {
      player.WaitFor<ace::game::CourseDemoScreen>();
      player.WaitFor<MenuScreen>();
    }
    return std::ranges::any_of(player.Asked(), [](const CourseNumber& number) {
      return ace::game::IsRemix(number.stage);
    });
  };
  CHECK(comes(ace::game::ALL_STAGES));
  CHECK(!comes(ace::game::STAGES));
}

TEST_CASE("a stage that is not open can't be started") {
  const Choice choice = GENERATE(Choice::RACING, Choice::PRACTICE);
  Player player;
  // 2-1.
  player.Choose(choice, 6);
  for (int i = 0; i < 200; ++i) {
    player.Tick();
  }
  CHECK(player.IsOn<MenuScreen>());
  CHECK(player.Asked().empty());
}

TEST_CASE("a race that fails in Racing is run again, five times") {
  Player player;
  player.StartRace(Choice::RACING);
  player.FinishRace();
  const CourseNumber second{.course = 1};
  for (int retries = 5; retries >= 0; --retries) {
    REQUIRE(player.IsOn<RaceScreen>());
    CHECK(player.Played().Setup().course == second);
    CHECK(player.Played().Setup().retries == retries);
    // The time runs out: 60 seconds x 1.5, and 2 more.
    player.Stop();
    CHECK(player.Race().RaceTicks() == 2789);
    CHECK(player.Race().FailureOf() == RaceScreen::Failure::TIME_OUT);
    // Then the time-out screen, and after the last the game over.
    int ticks = 0;
    while (player.IsOn<RaceScreen>() && !player.Race().IsFlyingBy()) {
      player.Tick();
      ++ticks;
    }
    const int timeOut = 334;
    const int gameOver = 61 + 182 + 31 + 61 + 182 + 91;
    CHECK(std::abs(ticks - (retries > 0 ? timeOut : gameOver)) <= 2);
  }
  CHECK(player.IsOn<MenuScreen>());
  // The same course is not loaded again.
  CHECK(player.Asked() == std::vector<CourseNumber>{{}, second});
}

TEST_CASE("Practice and Replay go back to the menu, however they end") {
  const Choice choice = GENERATE(Choice::PRACTICE, Choice::REPLAY);
  CAPTURE(choice);
  Player player;
  player.StartRace(choice, 2);
  CHECK(player.Played().Setup().mode ==
        (choice == Choice::PRACTICE ? RaceMode::PRACTICE : RaceMode::REPLAY));
  CHECK(player.Played().Setup().course == CourseNumber{.course = 2});
  SECTION("finished") {
    if (choice == Choice::PRACTICE) {
      player.FinishRace();
    } else {
      player.WaitFor<MenuScreen>();
    }
  }
  SECTION("left") {
    player.LeaveRace();
  }
  SECTION("failed, or left after the button paused it") {
    if (choice == Choice::PRACTICE) {
      player.Stop();
      player.WaitFor<MenuScreen>();
    } else {
      player.FlyBy();
      player.Press(Control::BUTTON);
      player.Press(Control::RIGHT);
      player.Press(Control::BUTTON);
      player.WaitFor<MenuScreen>();
    }
  }
  CHECK(player.IsOn<MenuScreen>());
}

TEST_CASE("the player's machine has its own steering and strength, only it") {
  const Choice choice = GENERATE(Choice::RACING, Choice::PRACTICE);
  // The one that steers the least and the one that steers the best.
  const auto [machine, percent] = GENERATE(std::pair{3, 75}, std::pair{4, 125});
  SaveData save;
  save.bestRanks.fill(Rank::A);
  Player player(CourseSet{}.set(), {}, save);
  player.StartRace(choice, 0, machine);
  REQUIRE(player.Played().Setup().machine == machine);
  player.FlyBy();
  const auto& cars = player.Race().Cars();
  CHECK(cars.front().State().steeringPercent == percent);
  const ace::game::MachineStrength strength = ace::game::StrengthOf(machine);
  CHECK(cars.front().State().strength == strength);
  for (std::size_t other = 1; other < cars.size(); ++other) {
    CHECK(cars.at(other).State().steeringPercent ==
          ace::game::ORIGINAL_STEERING);
    CHECK_FALSE(cars.at(other).State().strength);
  }
  // The settings keep the pick, not how it drives.
  CHECK(player.Played().Picked().steeringPercent ==
        ace::game::ORIGINAL_STEERING);
  if (choice == Choice::PRACTICE) {
    player.FinishRace();
    CHECK(player.Played().KeptReplay().steeringPercent == percent);
    CHECK(player.Played().KeptReplay().strength == strength);
  }
}

TEST_CASE("a replay drives as it was driven, whatever its machine does now") {
  const int percent = GENERATE(ace::game::ORIGINAL_STEERING, 90);
  Player player;
  Replay replay = ace::tests::DrivenOn(ace::tests::StraightCourse(), 3);
  replay.steeringPercent = percent;
  // The original's own say nothing of a strength, and get none from the menu.
  const auto strength = GENERATE(std::optional<ace::game::MachineStrength>{},
                                 std::optional(ace::game::MachineStrength{
                                     .topThrust = 2.8f,
                                     .boost = 9.0f,
                                     .jump = 4.5f,
                                 }));
  replay.strength = strength;
  player.Bring(replay);
  player.StartRace(Choice::REPLAY);
  // Not what the machine does that the menu stood on.
  CHECK(player.Played().Setup().machine == replay.machine);
  CHECK(player.Played().Setup().steeringPercent == percent);
  player.FlyBy();
  CHECK(player.Race().PlayersCar().State().steeringPercent == percent);
  CHECK(player.Played().Setup().strength == strength);
  const auto& cars = player.Race().Cars();
  CHECK(cars.front().State().strength == strength);
  for (std::size_t other = 1; other < cars.size(); ++other) {
    CHECK_FALSE(cars.at(other).State().strength);
  }
}

TEST_CASE("Practice keeps the best times, and a replay doesn't") {
  const Choice choice = GENERATE(Choice::PRACTICE, Choice::REPLAY);
  Player player;
  player.StartRace(choice, 2);
  const int before = player.Played().SaveCount();
  const CourseNumber course{.course = 2};
  if (choice == Choice::PRACTICE) {
    player.FinishRace();
    const auto& record = player.Played().Saved().RecordOf(course);
    CHECK(record.raceTime > 10.0);
    CHECK(record.raceTime < 30.0);
    CHECK(record.lap == record.raceTime);
    // With the replay, which nobody declined, and with the times.
    CHECK(player.Played().SaveCount() == before + 2);
  } else {
    player.WaitFor<MenuScreen>();
    CHECK(player.Played().Saved().RecordOf(course).raceTime ==
          ace::game::NO_TIME);
    CHECK(player.Played().SaveCount() == before);
  }
}

TEST_CASE("the attract mode's replay has all its machines and power again") {
  Player player;
  player.StartRace(Choice::RACING);
  player.FinishRace();
  // One machine lost on 1-2, then the power left from finishing it.
  player.Stop();
  while (!player.Race().IsFlyingBy()) {
    player.Tick();
  }
  player.FlyBy();
  // Along the wall for a while.
  for (int tick = 0; tick < 60; ++tick) {
    player.Tick({Control::BUTTON, Control::LEFT});
  }
  player.FinishRace();
  CHECK(player.Played().Setup().retries == 4);
  CHECK(player.Played().Setup().power < 100.0f);
  player.LeaveRace();
  // Left alone: a course demo, then a replay.
  player.WaitFor<CourseDemoScreen>();
  player.WaitFor<RaceScreen>();
  REQUIRE(player.Played().Setup().mode == RaceMode::REPLAY);
  CHECK(player.Played().Setup().retries == 5);
  CHECK(player.Played().Setup().power == 100.0f);
  CHECK(player.Race().PlayersCar().State().power == 100.0f);
}

TEST_CASE("the button ends a replay the attract mode shows") {
  using Phase = RaceScreen::Phase;
  const Phase from = GENERATE(Phase::FLY_BY, Phase::RACE, Phase::RESULTS);
  Player player;
  player.WaitFor<CourseDemoScreen>();
  player.WaitFor<RaceScreen>();
  REQUIRE(player.Played().Setup().mode == RaceMode::REPLAY);
  while (player.Race().CurrentPhase() != from) {
    player.Tick();
  }
  player.Tick();
  const SaveData before = player.Played().Saved();
  player.Press(Control::BUTTON);
  REQUIRE(player.IsOn<RaceScreen>());
  CHECK(player.Race().CurrentPhase() == Phase::CLOSING);
  // Nobody holds its wheel while the doors close.
  CHECK(player.Race().PlayersCar().State().drivesItself);
  // As long as the doors take after a course demo.
  constexpr int DOORS = 62;
  for (int i = 0; i < DOORS; ++i) {
    player.Tick();
  }
  CHECK(player.IsOn<MenuScreen>());
  CHECK(player.Played().Saved() == before);
}

TEST_CASE("only a replay the player picked is paused by the button") {
  using Phase = RaceScreen::Phase;
  Player player;
  player.WaitFor<CourseDemoScreen>();
  player.WaitFor<RaceScreen>();
  player.FlyBy();
  // Going back pauses both.
  player.Press(Control::BACK);
  CHECK(player.Race().CurrentPhase() == Phase::PAUSE);
  player.Press(Control::RIGHT);
  player.Press(Control::BUTTON);
  CHECK(player.Race().CurrentPhase() == Phase::LEAVING);
  player.StartRace(Choice::REPLAY);
  player.FlyBy();
  player.Press(Control::BUTTON);
  CHECK(player.Race().CurrentPhase() == Phase::PAUSE);
}

TEST_CASE("a replay is asked for each time, and its machine is taken") {
  Player player;
  player.StartRace(Choice::REPLAY, 2);
  const CourseNumber course{.course = 2};
  CHECK(player.AskedReplays() == std::vector{course});
  CHECK(player.Asked() == std::vector{course});
  CHECK(player.Played().Setup().machine == 6);
  CHECK(player.Race().MachineOf(0) == 6);
  player.LeaveRace();
  // The race is forgotten, with its machine.
  CHECK(player.Played().Setup() == RaceSetup{});
  player.Bring(ace::tests::DrivenOn(ace::tests::StraightCourse(), 1));
  // The same course is not loaded again.
  player.StartRace(Choice::REPLAY, 2);
  CHECK(player.AskedReplays() == std::vector{course, course});
  CHECK(player.Asked() == std::vector{course});
  CHECK(player.Race().MachineOf(0) == 1);
}

TEST_CASE("a replay that can't be read leads back to the menu") {
  Player player;
  player.Bring(std::nullopt);
  player.Choose(Choice::REPLAY, 2);
  while (player.AskedReplays().empty()) {
    player.Tick();
  }
  REQUIRE(player.IsOn<MenuScreen>());
  CHECK(player.Asked().empty());
  // The course counts as having none, so it can't be chosen again.
  CHECK(!player.Played().Replays().test(2));
  CHECK(player.Played().Replays().count() ==
        static_cast<std::size_t>(ace::game::COURSE_PLACES) - 1);
  player.Choose(Choice::REPLAY, 2);
  for (int i = 0; i < 200; ++i) {
    player.Tick();
  }
  CHECK(player.IsOn<MenuScreen>());
  CHECK(player.AskedReplays().size() == 1);
  // The other replays still play.
  player.Bring(ace::tests::DrivenOn(ace::tests::StraightCourse()));
  player.Press(Control::RIGHT);
  for (int i = 0; i < 20; ++i) {
    player.Tick();
  }
  player.Press(Control::BUTTON);
  player.WaitFor<RaceScreen>();
  CHECK(player.IsOn<RaceScreen>());
}

TEST_CASE("a race that is saved can be watched, the same to the last tick") {
  Player player{CourseSet{}};
  player.StartRace(Choice::PRACTICE, 2);
  CHECK(player.Played().KeptReplayCount() == 0);
  player.FinishRace();
  const Game& game = player.Played();
  CHECK(game.KeptReplayCount() == 1);
  CHECK(game.KeptReplayCourse() == CourseNumber{.course = 2});
  CHECK(game.Replays() == CourseSet{}.set(2));
  const double time = game.Saved().RecordOf({.course = 2}).raceTime;
  CHECK(game.KeptReplay().seconds == time);
  player.Bring(game.KeptReplay());
  player.StartRace(Choice::REPLAY, 2);
  REQUIRE(game.Setup().mode == RaceMode::REPLAY);
  player.FlyBy();
  while (player.Race().CurrentPhase() == RaceScreen::Phase::RACE) {
    player.Tick();
  }
  CHECK(player.Race().CurrentPhase() == RaceScreen::Phase::RESULTS);
  CHECK(player.Race().Clock().Time() == time);
  player.WaitFor<MenuScreen>();
  CHECK(game.KeptReplayCount() == 1);
}

TEST_CASE("leaving a race in Racing goes back to the menu") {
  Player player;
  player.StartRace(Choice::RACING);
  player.LeaveRace();
  CHECK(player.Played().Setup().retries == 5);
}

TEST_CASE("the menu left alone shows a course demo, then a replay") {
  Player player;
  player.WaitFor<MenuScreen>();
  player.WaitFor<CourseDemoScreen>();
  CHECK(player.Played().Setup().course == CourseNumber{});
  player.WaitFor<MenuScreen>();
  player.WaitFor<RaceScreen>();
  CHECK(player.Played().Setup().mode == RaceMode::REPLAY);
  CHECK(player.Played().Setup().course != CourseNumber{});
}

TEST_CASE("without replays the menu left alone shows only course demos") {
  Player player{CourseSet{}};
  for (int turn = 0; turn < 3; ++turn) {
    player.WaitFor<MenuScreen>();
    while (player.IsOn<MenuScreen>()) {
      player.Tick();
    }
    REQUIRE(player.IsOn<CourseDemoScreen>());
  }
}

TEST_CASE("the fingerprint tells apart what will go another way") {
  // The replays decide what the attract mode shows.
  const Game without(1);
  const Game with(1, CourseSet{}.set());
  CHECK(without.StateFingerprint() != with.StateFingerprint());
  CHECK(without.StateFingerprint() == Game(1).StateFingerprint());
  // The last pick decides where the menu opens.
  const Game picked(1, {}, {}, RaceSetup{.machine = 1});
  CHECK(without.StateFingerprint() != picked.StateFingerprint());
}

TEST_CASE("the menu opens on the player's last race, not the attract mode's") {
  Player player;
  CHECK(player.Played().Picked() == RaceSetup{});
  player.StartRace(Choice::PRACTICE, 3);
  player.LeaveRace();
  const RaceSetup practice{
      .mode = RaceMode::PRACTICE,
      .course = {.course = 3},
  };
  CHECK(player.Played().Picked() == practice);
  const auto chosen = [&player] {
    return std::get<MenuScreen>(player.Played().CurrentScreen()).Chosen();
  };
  CHECK(chosen() == Choice::PRACTICE);
  // Left alone: a course demo, then a replay.
  player.WaitFor<CourseDemoScreen>();
  player.WaitFor<MenuScreen>();
  player.WaitFor<RaceScreen>();
  REQUIRE(player.Played().Setup().mode == RaceMode::REPLAY);
  player.WaitFor<MenuScreen>();
  CHECK(player.Played().Picked() == practice);
  CHECK(chosen() == Choice::PRACTICE);
  player.StartRace(Choice::REPLAY, 8);
  CHECK(player.Played().Setup().course == CourseNumber::At(8));
  CHECK(player.Played().Picked() ==
        RaceSetup{.mode = RaceMode::REPLAY, .course = CourseNumber::At(8)});
}

TEST_CASE("every race picked in the menu is to be saved, the same one too") {
  Player player;
  player.WaitFor<MenuScreen>();
  const int before = player.Played().SaveCount();
  player.StartRace(Choice::PRACTICE, 3);
  CHECK(player.Played().SaveCount() == before + 1);
  player.LeaveRace();
  player.StartRace(Choice::PRACTICE, 3);
  CHECK(player.Played().SaveCount() == before + 2);
}

TEST_CASE("a game started with a pick opens its menu on it") {
  const RaceSetup picked{
      .mode = RaceMode::REPLAY,
      .course = {.stage = 1, .course = 2},
      .machine = 4,
  };
  Player player(CourseSet{}.set(), picked);
  CHECK(player.Played().Picked() == picked);
  player.WaitFor<MenuScreen>();
  CHECK(std::get<MenuScreen>(player.Played().CurrentScreen()).Chosen() ==
        Choice::REPLAY);
  player.StartRace(Choice::PRACTICE);
  CHECK(player.Played().Setup().course == CourseNumber{});
  CHECK(player.Played().Picked() == RaceSetup{.mode = RaceMode::PRACTICE});
}
