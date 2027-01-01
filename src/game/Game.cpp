#include "game/Game.hpp"

#include "game/base/Fingerprint.hpp"
#include "game/car/Machines.hpp"

#include <cassert>
#include <cstddef>
#include <utility>

namespace ace::game {

  Game::Game(std::uint64_t seed, const CourseSet& replays, const SaveData& save,
             const RaceSetup& picked, int stages, bool hasWindow)
      : stages(stages),
        hasWindow(hasWindow),
        picked(picked),
        random(seed),
        looks(~seed),
        replays(replays),
        save(save) {
    // Original: 0x41d340, where a new size counts only from the next start.
    this->save.options.screenSize = save.options.chosenScreenSize;
    if (save.options.skipsIntro) {
      OpenMenu();
    }
  }

  void Game::Advance(const ControlSet& held) {
    sounds = {};
    if (needsReplay || needsCourse) {
      return;
    }
    controls.Advance(held);
    // The setting as it was: turning the effects off still clicks, turning
    // them on doesn't yet.
    const bool isHeard = save.options.soundEffects;
    std::visit([this](auto& current) { Run(current); }, screen);
    if (!isHeard) {
      sounds = {};
    }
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
      OpenMenu();
      return;
    }
    // The replay picks the machine. Original: 0x41f2e0, in Course_Setup.
    setup.machine = needed->machine;
    setup.steeringPercent = needed->steeringPercent;
    setup.strength = needed->strength;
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

  void Game::NoteWindow(bool isFullscreen,
                        const std::optional<WindowSize>& ownSize) {
    save.options.fullscreen = isFullscreen;
    save.options.ownSize = ownSize;
  }

  const Screen& Game::CurrentScreen() const {
    return screen;
  }

  bool Game::IsLeaving() const {
    if (const auto* const menu = std::get_if<MenuScreen>(&screen)) {
      return menu->CurrentPage() == MenuScreen::Page::TO_EXIT;
    }
    return std::holds_alternative<ExitScreen>(screen);
  }

  const Course& Game::CurrentCourse() const {
    return course;
  }

  const RaceSetup& Game::Setup() const {
    return setup;
  }

  const RaceSetup& Game::Picked() const {
    return picked;
  }

  const SaveData& Game::Saved() const {
    return save;
  }

  const CourseSet& Game::Replays() const {
    return replays;
  }

  int Game::DeletionCount() const {
    return deletionCount;
  }

  void Game::NoteDeletion(bool isAll, const CourseSet& replaysLeft) {
    replays = replaysLeft;
    if (auto* const menu = std::get_if<MenuScreen>(&screen)) {
      menu->NoteDeletion(isAll);
    }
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

  const TickSounds& Game::Sounds() const {
    return sounds;
  }

  std::optional<Tune> Game::Music() const {
    return save.options.music ? tune : std::nullopt;
  }

  void Game::Run(OpeningScreen& opening) {
    if (opening.Advance(controls)) {
      OpenMenu();
    }
  }

  void Game::Run(MenuScreen& menu) {
    const Options before = save.options;
    const std::optional<MenuScreen::Event> event =
        menu.Advance(controls, replays, save);
    if (const auto sound = menu.SoundStarted()) {
      sounds.Start(*sound);
    }
    // The original starts the menu's tune again with every change of the sound,
    // where the music and the effects are one setting.
    if (save.options.music != before.music) {
      PlayTune(Tune::MENU);
    }
    if (!event) {
      return;
    }
    switch (*event) {
      case MenuScreen::Event::RACE:
        picked = menu.Setup();
        setup = picked;
        setup.steeringPercent = SteeringPercentOf(setup.machine);
        setup.strength = StrengthOf(setup.machine);
        ++saveCount;
        GoTo(Destination::RACE);
        break;
      case MenuScreen::Event::ATTRACT:
        ShowAttractMode();
        break;
      case MenuScreen::Event::EXIT:
        screen = ExitScreen{};
        tune.reset();
        break;
      case MenuScreen::Event::SETTINGS_KEPT:
        ++saveCount;
        break;
      case MenuScreen::Event::SAVE_DELETED: {
        SaveData fresh;
        fresh.options = save.options;
        save = fresh;
        picked = {};
        ++deletionCount;
        ++saveCount;
        break;
      }
    }
  }

  void Game::Run(RaceScreen& race) {
    const std::optional<RaceScreen::Event> event =
        race.Advance(course, controls);
    sounds = race.Sounds();
    // The next race starts with it. It is a setting only, so the save has
    // nothing new.
    if (race.PickedView() != save.options.cameraView &&
        setup.mode != RaceMode::REPLAY) {
      save.options.cameraView = race.PickedView();
    }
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
        OpenMenu();
        break;
    }
  }

  void Game::Run(CourseDemoScreen& demo) {
    const bool isOver = demo.Advance(course, controls);
    sounds = demo.Sounds();
    if (isOver) {
      OpenMenu();
    }
  }

  void Game::Run(ClosingScreen& closing) {
    const bool isOver = closing.Advance(controls);
    if (closing.SoundsRank()) {
      sounds.Start(Sound::LAP);
    }
    if (!isOver) {
      return;
    }
    if (closing.ShowsCredits()) {
      screen = OpeningScreen{};
      tune.reset();
    } else {
      OpenMenu();
    }
  }

  void Game::Run(ExitScreen& /*exit*/) {}

  // Original: 0x419600, in Menu_Init.
  void Game::OpenMenu() {
    setup = {};
    RaceSetup start = picked;
    if (start.course.stage >= stages) {
      // On the remix, which this time isn't there. The pick stays for when it
      // is again.
      start.course = {};
    }
    screen = MenuScreen(start, stages, hasWindow);
    PlayTune(Tune::MENU);
  }

  void Game::ShowAttractMode() {
    const AttractMode::Turn turn =
        attractMode.Next(random, replays, save, stages);
    ++saveCount;
    setup.course = turn.course;
    setup.machine = turn.machine;
    if (turn.isReplay) {
      setup.mode = RaceMode::REPLAY;
      setup.isAttract = true;
      GoTo(Destination::RACE);
    } else {
      GoTo(Destination::COURSE_DEMO);
    }
  }

  void Game::FinishRace(float power, double time) {
    if (setup.mode != RaceMode::RACING) {
      OpenMenu();
      return;
    }
    // What is left goes on to the next course.
    setup.power = power;
    setup.courseTimes.at(static_cast<std::size_t>(setup.course.course)) =
        static_cast<float>(time);
    ++setup.course.course;
    if (setup.course.course == CoursesIn(setup.course.stage)) {
      const Rank rank = RankStage(setup.course.stage, setup.courseTimes,
                                  setup.retries, setup.power);
      const bool wasFinished = save.HasFinishedOriginal();
      save.Keep(setup.course.stage, rank);
      ++saveCount;
      setup.course.course = 0;
      // The original shows the credits after every stage. Here they come
      // once, with the last rank that was missing.
      const bool isLastLeft = !wasFinished && save.HasFinishedOriginal();
      screen = ClosingScreen(rank, isLastLeft ? ClosingScreen::Kind::CREDITS
                                              : ClosingScreen::Kind::RANK);
      PlayTune(Tune::CLOSING);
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
      OpenMenu();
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
    // Not a sound while the next course is read.
    tune.reset();
    needsReplay = next == Destination::RACE && setup.mode == RaceMode::REPLAY;
    needsCourse = courseNumber != setup.course;
    if (!needsReplay && !needsCourse) {
      Start();
    }
  }

  void Game::PlayTune(int number) {
    ++tunesStarted;
    tune = {.number = number, .start = tunesStarted};
  }

  // Both play the course's tune, from its beginning.
  void Game::Start() {
    PlayTune(Tune::FIRST_COURSE + course.music);
    switch (destination) {
      case Destination::RACE:
        screen =
            RaceScreen(course, setup, looks.Next(),
                       std::exchange(nextReplay, {}), save.options.cameraView);
        break;
      case Destination::COURSE_DEMO:
        screen = CourseDemoScreen(course, looks.Next());
        break;
    }
  }

  std::uint64_t Game::StateFingerprint() const {
    Fingerprint fingerprint;
    fingerprint.Add(stages);
    fingerprint.Add(hasWindow);
    fingerprint.Add(screen.index());
    std::visit(
        [&fingerprint](const auto& current) { current.AddTo(fingerprint); },
        screen);
    controls.AddTo(fingerprint);
    setup.AddTo(fingerprint);
    picked.AddTo(fingerprint);
    random.AddTo(fingerprint);
    looks.AddTo(fingerprint);
    save.AddTo(fingerprint);
    fingerprint.Add(saveCount);
    fingerprint.Add(deletionCount);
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
