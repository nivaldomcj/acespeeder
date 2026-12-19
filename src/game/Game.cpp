#include "game/Game.hpp"

#include "game/Fingerprint.hpp"

#include <cassert>
#include <cstddef>
#include <utility>

namespace ace::game {

  Game::Game(std::uint64_t seed, const CourseSet& replays, const SaveData& save)
      : random(seed), looks(~seed), replays(replays), save(save) {}

  void Game::Advance(const ControlSet& held) {
    if (needsReplay || needsCourse) {
      return;
    }
    controls.Advance(held);
    std::visit([this](auto& current) { Run(current); }, screen);
  }

  std::optional<CourseNumber> Game::NeededReplay() const {
    return needsReplay ? std::optional(setup.course) : std::nullopt;
  }

  void Game::GiveReplay(std::optional<Replay> needed) {
    assert(needsReplay);
    needsReplay = false;
    if (!needed) {
      needsCourse = false;
      replays.reset(static_cast<std::size_t>(setup.course.Index()));
      screen = MenuScreen(setup);
      return;
    }
    // The replay picks the machine. Original: 0x41f2e0, in Course_Setup.
    setup.machine = needed->machine;
    nextReplay = *std::move(needed);
    if (!needsCourse) {
      Start();
    }
  }

  std::optional<CourseNumber> Game::NeededCourse() const {
    return needsCourse && !needsReplay ? std::optional(setup.course)
                                       : std::nullopt;
  }

  void Game::GiveCourse(Course needed) {
    assert(needsCourse && !needsReplay);
    course = std::move(needed);
    courseNumber = setup.course;
    needsCourse = false;
    Start();
  }

  const Screen& Game::CurrentScreen() const {
    return screen;
  }

  const Course& Game::CurrentCourse() const {
    return course;
  }

  const RaceSetup& Game::Setup() const {
    return setup;
  }

  const SaveData& Game::Saved() const {
    return save;
  }

  const CourseSet& Game::Replays() const {
    return replays;
  }

  int Game::SaveCount() const {
    return saveCount;
  }

  const Replay& Game::KeptReplay() const {
    return keptReplay;
  }

  CourseNumber Game::KeptReplayCourse() const {
    return keptReplayCourse;
  }

  int Game::KeptReplayCount() const {
    return keptReplayCount;
  }

  void Game::Run(OpeningScreen& opening) {
    if (opening.Advance(controls)) {
      screen = MenuScreen(setup);
    }
  }

  void Game::Run(MenuScreen& menu) {
    const std::optional<MenuScreen::End> end =
        menu.Advance(controls, replays, save);
    if (!end) {
      return;
    }
    switch (*end) {
      case MenuScreen::End::RACE:
        setup = menu.Setup();
        GoTo(Destination::RACE);
        break;
      case MenuScreen::End::ATTRACT:
        ShowAttractMode();
        break;
      case MenuScreen::End::EXIT:
        screen = ExitScreen{};
        break;
    }
  }

  void Game::Run(RaceScreen& race) {
    const std::optional<RaceScreen::Event> event =
        race.Advance(course, controls);
    if (!event) {
      return;
    }
    switch (*event) {
      case RaceScreen::Event::REPLAY_SAVED:
        KeepReplay(race);
        break;
      case RaceScreen::Event::RESULTS_TAKEN:
        KeepRecords(race);
        break;
      case RaceScreen::Event::FINISHED:
        FinishRace(race.PlayersCar().State().power, race.Clock().Time());
        break;
      case RaceScreen::Event::FAILED:
        FailRace();
        break;
      case RaceScreen::Event::GAME_OVER:
      case RaceScreen::Event::QUIT:
        screen = MenuScreen(setup);
        break;
    }
  }

  void Game::Run(CourseDemoScreen& demo) {
    if (demo.Advance(course, controls)) {
      screen = MenuScreen(setup);
    }
  }

  void Game::Run(ClosingScreen& closing) {
    if (closing.Advance()) {
      screen = OpeningScreen{};
    }
  }

  void Game::Run(ExitScreen& /*exit*/) {}

  void Game::ShowAttractMode() {
    const AttractMode::Turn turn = attractMode.Next(random, replays, save);
    ++saveCount;
    setup.course = turn.course;
    setup.machine = turn.machine;
    if (turn.isReplay) {
      setup.mode = RaceMode::REPLAY;
      // Whatever the last race left. Original: 0x422bc1.
      setup.retries = FULL_RETRIES;
      setup.power = FULL_POWER;
      GoTo(Destination::RACE);
    } else {
      GoTo(Destination::COURSE_DEMO);
    }
  }

  void Game::FinishRace(float power, double time) {
    if (setup.mode != RaceMode::RACING) {
      screen = MenuScreen(setup);
      return;
    }
    // What is left goes on to the next course.
    setup.power = power;
    setup.courseTimes.at(static_cast<std::size_t>(setup.course.course)) =
        static_cast<float>(time);
    ++setup.course.course;
    if (setup.course.course == COURSES_PER_STAGE) {
      const Rank rank = RankStage(setup.course.stage, setup.courseTimes,
                                  setup.retries, setup.power);
      save.Keep(setup.course.stage, rank);
      ++saveCount;
      setup.course.course = 0;
      screen = ClosingScreen(rank);
      return;
    }
    GoTo(Destination::RACE);
  }

  void Game::KeepReplay(const RaceScreen& race) {
    keptReplay = race.RaceReplay();
    keptReplayCourse = setup.course;
    ++keptReplayCount;
    replays.set(static_cast<std::size_t>(setup.course.Index()));
    // The original writes its save here too. Original: 0x41214c.
    ++saveCount;
  }

  void Game::KeepRecords(const RaceScreen& race) {
    if (setup.mode == RaceMode::REPLAY) {
      return;
    }
    save.Keep(setup.course, race.Clock().Time(), race.BestLap());
    ++saveCount;
  }

  void Game::FailRace() {
    if (setup.mode != RaceMode::RACING) {
      screen = MenuScreen(setup);
      return;
    }
    // Once more, at full power: the race goes to the game over when there
    // are no machines left.
    --setup.retries;
    setup.power = FULL_POWER;
    GoTo(Destination::RACE);
  }

  void Game::GoTo(Destination next) {
    destination = next;
    needsReplay = next == Destination::RACE && setup.mode == RaceMode::REPLAY;
    needsCourse = courseNumber != setup.course;
    if (!needsReplay && !needsCourse) {
      Start();
    }
  }

  void Game::Start() {
    switch (destination) {
      case Destination::RACE:
        screen = RaceScreen(course, setup, looks.Next(),
                            std::exchange(nextReplay, {}));
        break;
      case Destination::COURSE_DEMO:
        screen = CourseDemoScreen(course, looks.Next());
        break;
    }
  }

  std::uint64_t Game::StateFingerprint() const {
    Fingerprint fingerprint;
    fingerprint.Add(screen.index());
    std::visit(
        [&fingerprint](const auto& current) { current.AddTo(fingerprint); },
        screen);
    controls.AddTo(fingerprint);
    setup.AddTo(fingerprint);
    random.AddTo(fingerprint);
    looks.AddTo(fingerprint);
    save.AddTo(fingerprint);
    fingerprint.Add(saveCount);
    // The kept replay is only handed out: the race it came from is in here
    // already.
    fingerprint.Add(keptReplayCount);
    attractMode.AddTo(fingerprint);
    fingerprint.Add(static_cast<int>(destination));
    fingerprint.Add(needsReplay);
    fingerprint.Add(needsCourse);
    nextReplay.AddTo(fingerprint);
    fingerprint.Add(courseNumber ? courseNumber->Index() : -1);
    fingerprint.Add(replays.to_ullong());
    return fingerprint.Value();
  }

}  // namespace ace::game
