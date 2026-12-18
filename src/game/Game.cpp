#include "game/Game.hpp"

#include "game/Fingerprint.hpp"

#include <cassert>
#include <utility>

namespace ace::game {

  Game::Game(std::uint64_t seed, const CourseSet& replays)
      : random(seed), looks(~seed), replays(replays) {}

  void Game::Advance(const ControlSet& held) {
    if (isWaiting) {
      return;
    }
    controls.Advance(held);
    std::visit([this](auto& current) { Run(current); }, screen);
  }

  std::optional<CourseNumber> Game::NeededCourse() const {
    return isWaiting ? std::optional(setup.course) : std::nullopt;
  }

  void Game::GiveCourse(Course needed) {
    assert(isWaiting);
    course = std::move(needed);
    courseNumber = setup.course;
    isWaiting = false;
    Start();
  }

  const Screen& Game::CurrentScreen() const {
    return screen;
  }

  const RaceSetup& Game::Setup() const {
    return setup;
  }

  void Game::Run(OpeningScreen& opening) {
    if (opening.Advance(controls)) {
      screen = MenuScreen(setup);
    }
  }

  void Game::Run(MenuScreen& menu) {
    const std::optional<MenuScreen::End> end = menu.Advance(controls, replays);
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
    if (const auto end = race.Advance(course, controls)) {
      FinishRace(*end);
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
    const AttractMode::Turn turn = attractMode.Next(random, replays);
    setup.course = turn.course;
    setup.machine = turn.machine;
    if (turn.isReplay) {
      setup.mode = RaceMode::REPLAY;
      GoTo(Destination::RACE);
    } else {
      GoTo(Destination::COURSE_DEMO);
    }
  }

  void Game::FinishRace(RaceScreen::End end) {
    if (setup.mode != RaceMode::RACING || end == RaceScreen::End::QUIT) {
      screen = MenuScreen(setup);
      return;
    }
    if (end == RaceScreen::End::FAILED) {
      // Once more, at full power, as long as there are machines left.
      --setup.retries;
      setup.power = FULL_POWER;
      if (setup.retries < 0) {
        screen = MenuScreen(setup);
        return;
      }
    } else {
      ++setup.course.course;
      if (setup.course.course == COURSES_PER_STAGE) {
        setup.course.course = 0;
        screen = ClosingScreen{};
        return;
      }
    }
    GoTo(Destination::RACE);
  }

  void Game::GoTo(Destination next) {
    destination = next;
    if (courseNumber == setup.course) {
      Start();
    } else {
      isWaiting = true;
    }
  }

  void Game::Start() {
    switch (destination) {
      case Destination::RACE:
        screen = RaceScreen(course, setup, looks.Next());
        break;
      case Destination::COURSE_DEMO:
        screen = CourseDemoScreen(course);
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
    attractMode.AddTo(fingerprint);
    fingerprint.Add(static_cast<int>(destination));
    fingerprint.Add(isWaiting);
    fingerprint.Add(courseNumber ? courseNumber->Index() : -1);
    fingerprint.Add(replays.to_ullong());
    return fingerprint.Value();
  }

}  // namespace ace::game
