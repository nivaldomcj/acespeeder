#include "GamePlayer.hpp"
#include "MadeCourse.hpp"
#include "game/Game.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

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
using ace::game::Rank;
using ace::game::Replay;

namespace {

  // Plays a game on made-up straights and remembers which ones it asked
  // for.
  class Player {
  public:
    explicit Player(const CourseSet& replays = CourseSet{}.set())
        : game(7, replays) {}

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

    // From the opening or the title to the menu's choices.
    void OpenMenu() {
      WaitFor<MenuScreen>();
      for (int i = 0; i < 40; ++i) {
        Tick();
      }
      Press(Control::BUTTON);
    }

    // Starts a race from the menu's choices; they begin with Racing.
    void StartRace(int choicesDown, int coursesRight = 0) {
      Choose(choicesDown, coursesRight);
      Press(Control::BUTTON);
      WaitFor<RaceScreen>();
    }

    // Moves the menu's choice; it begins with Racing.
    void Choose(int choicesDown, int coursesRight) {
      for (int i = 0; i < choicesDown; ++i) {
        Press(Control::DOWN);
      }
      for (int i = 0; i < coursesRight; ++i) {
        Press(Control::RIGHT);
      }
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

    // Drives the race to its end, straight on, and through the results.
    void FinishRace() {
      constexpr int LONGEST = 3000;
      FlyBy();
      ace::tests::SideLane lane;
      for (int tick = 0; Race().CurrentPhase() == RaceScreen::Phase::RACE;
           ++tick) {
        REQUIRE(tick < LONGEST);
        Tick(lane.Next(Race().PlayersCar().State()));
      }
      REQUIRE(Race().CurrentPhase() == RaceScreen::Phase::RESULTS);
      for (int tick = 0; IsOn<RaceScreen>() && !Race().IsFlyingBy(); ++tick) {
        REQUIRE(tick < LONGEST);
        Press(Control::BUTTON);
      }
    }

    // Stops to one side, out of the others' way, until the time is out.
    void Stop() {
      FlyBy();
      ace::tests::SideLane lane;
      while (IsOn<RaceScreen>() &&
             Race().CurrentPhase() == RaceScreen::Phase::RACE) {
        Tick(lane.Next(Race().PlayersCar().State(), false));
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
    Game game;
    std::vector<CourseNumber> asked;
    std::vector<CourseNumber> askedReplays;
    std::optional<Replay> replay =
        ace::tests::DrivenOn(ace::tests::StraightCourse(), 6);
  };

  constexpr int PRACTICE = 1;
  constexpr int REPLAY = 2;
  constexpr int EXIT = 3;

}  // namespace

TEST_CASE("the game starts with the opening, and the menu follows") {
  Player player;
  CHECK(player.IsOn<OpeningScreen>());
  player.WaitFor<MenuScreen>();
}

TEST_CASE("the menu leads out of the game") {
  Player player;
  player.OpenMenu();
  for (int i = 0; i < EXIT; ++i) {
    player.Press(Control::DOWN);
  }
  player.Press(Control::BUTTON);
  player.WaitFor<ExitScreen>();
  // There is nothing after it.
  player.Press(Control::BUTTON);
  CHECK(player.IsOn<ExitScreen>());
}

TEST_CASE("a race waits for its course") {
  Game game(1);
  const auto run = [&](int ticks, const ControlSet& held) {
    for (int i = 0; i < ticks; ++i) {
      game.Advance(held);
    }
  };
  run(1400, {});
  run(1, {Control::BUTTON});
  run(1, {});
  run(1, {Control::BUTTON});
  CHECK_FALSE(game.NeededCourse().has_value());
  run(100, {});
  CHECK(game.NeededCourse() == CourseNumber{});
  // Time stands still and the menu stays until the course comes.
  const auto before = game.StateFingerprint();
  run(10, {Control::BUTTON});
  CHECK(game.StateFingerprint() == before);
  CHECK(std::holds_alternative<MenuScreen>(game.CurrentScreen()));
  game.GiveCourse(ace::tests::WideRing());
  CHECK_FALSE(game.NeededCourse().has_value());
  CHECK(std::holds_alternative<RaceScreen>(game.CurrentScreen()));
}

TEST_CASE("Racing runs a stage's six courses, then the closing sequence") {
  Player player;
  player.OpenMenu();
  // Course 1-3 is chosen: the stage starts with its first one all the same.
  player.StartRace(0, 2);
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
  const Rank rank =
      std::get<ClosingScreen>(player.Played().CurrentScreen()).StageRank();
  CHECK(rank != Rank::NONE);
  CHECK(player.Played().Saved().bestRanks.front() == rank);
  CHECK(player.Played().Saved().IsOpen(1));
  player.WaitFor<OpeningScreen>();
}

TEST_CASE("a stage that is not open can't be started") {
  const int choice = GENERATE(0, PRACTICE);
  Player player;
  player.OpenMenu();
  // 2-1.
  player.Choose(choice, 6);
  player.Press(Control::BUTTON);
  for (int i = 0; i < 200; ++i) {
    player.Tick();
  }
  CHECK(player.IsOn<MenuScreen>());
  CHECK(player.Asked().empty());
}

TEST_CASE("a race that fails in Racing is run again, five times") {
  Player player;
  player.OpenMenu();
  player.StartRace(0);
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
  const int choice = GENERATE(PRACTICE, REPLAY);
  CAPTURE(choice);
  Player player;
  player.OpenMenu();
  player.StartRace(choice, 2);
  CHECK(player.Played().Setup().mode ==
        (choice == PRACTICE ? RaceMode::PRACTICE : RaceMode::REPLAY));
  CHECK(player.Played().Setup().course == CourseNumber{.course = 2});
  SECTION("finished") {
    if (choice == PRACTICE) {
      player.FinishRace();
    } else {
      player.WaitFor<MenuScreen>();
    }
  }
  SECTION("left") {
    player.LeaveRace();
  }
  SECTION("failed, or left after the button paused it") {
    if (choice == PRACTICE) {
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

TEST_CASE("Practice keeps the best times, and a replay doesn't") {
  const int choice = GENERATE(PRACTICE, REPLAY);
  Player player;
  player.OpenMenu();
  player.StartRace(choice, 2);
  const int before = player.Played().SaveCount();
  const CourseNumber course{.course = 2};
  if (choice == PRACTICE) {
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
  player.OpenMenu();
  player.StartRace(0);
  player.FinishRace();
  // One machine lost on 1-2, then the power left from finishing it.
  player.Stop();
  while (!player.Race().IsFlyingBy()) {
    player.Tick();
  }
  player.FinishRace();
  player.LeaveRace();
  CHECK(player.Played().Setup().retries == 4);
  const float power = player.Played().Setup().power;
  CHECK(power < 100.0f);
  // Left alone: a course demo, then a replay.
  player.WaitFor<CourseDemoScreen>();
  player.WaitFor<RaceScreen>();
  REQUIRE(player.Played().Setup().mode == RaceMode::REPLAY);
  CHECK(player.Played().Setup().retries == 5);
  CHECK(player.Played().Setup().power == 100.0f);
  CHECK(player.Race().PlayersCar().State().power == 100.0f);
}

TEST_CASE("a replay is asked for each time, and its machine is taken") {
  Player player;
  player.OpenMenu();
  player.StartRace(REPLAY, 2);
  const CourseNumber course{.course = 2};
  CHECK(player.AskedReplays() == std::vector{course});
  CHECK(player.Asked() == std::vector{course});
  CHECK(player.Played().Setup().machine == 6);
  CHECK(player.Race().MachineOf(0) == 6);
  player.LeaveRace();
  // The menu keeps the replay's machine, as the original does, and the same
  // course is not loaded again.
  CHECK(std::get<MenuScreen>(player.Played().CurrentScreen()).Setup().machine ==
        6);
  player.Bring(ace::tests::DrivenOn(ace::tests::StraightCourse(), 1));
  player.OpenMenu();
  // Replay and the course are still chosen.
  player.StartRace(0);
  CHECK(player.AskedReplays() == std::vector{course, course});
  CHECK(player.Asked() == std::vector{course});
  CHECK(player.Race().MachineOf(0) == 1);
}

TEST_CASE("a replay that can't be read leads back to the menu") {
  Player player;
  player.Bring(std::nullopt);
  player.OpenMenu();
  player.Choose(REPLAY, 2);
  player.Press(Control::BUTTON);
  while (player.AskedReplays().empty()) {
    player.Tick();
  }
  REQUIRE(player.IsOn<MenuScreen>());
  CHECK(player.Asked().empty());
  // The course counts as having none, so it can't be chosen again.
  CHECK(!player.Played().Replays().test(2));
  CHECK(player.Played().Replays().count() == ace::game::COURSES - 1);
  player.OpenMenu();
  player.Press(Control::BUTTON);
  for (int i = 0; i < 200; ++i) {
    player.Tick();
  }
  CHECK(player.IsOn<MenuScreen>());
  CHECK(player.AskedReplays().size() == 1);
  // The other replays still play.
  player.Bring(ace::tests::DrivenOn(ace::tests::StraightCourse()));
  player.StartRace(0, 1);
  CHECK(player.IsOn<RaceScreen>());
}

TEST_CASE("a race that is saved can be watched, the same to the last tick") {
  Player player{CourseSet{}};
  player.OpenMenu();
  player.StartRace(PRACTICE, 2);
  CHECK(player.Played().KeptReplayCount() == 0);
  player.FinishRace();
  const Game& game = player.Played();
  CHECK(game.KeptReplayCount() == 1);
  CHECK(game.KeptReplayCourse() == CourseNumber{.course = 2});
  CHECK(game.Replays() == CourseSet{}.set(2));
  const double time = game.Saved().RecordOf({.course = 2}).raceTime;
  CHECK(game.KeptReplay().seconds == time);
  player.Bring(game.KeptReplay());
  player.OpenMenu();
  player.StartRace(1);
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
  player.OpenMenu();
  player.StartRace(0);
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
}
