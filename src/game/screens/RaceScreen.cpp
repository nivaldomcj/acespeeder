#include "game/screens/RaceScreen.hpp"

#include "game/base/Random.hpp"
#include "game/base/Ticks.hpp"
#include "game/course/Road.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace ace::game {

  namespace {

    float Progress(double value) {
      return static_cast<float>(value);
    }

    // A word that goes away: from 1 to 2 at 0.02 a step.
    float Going(double time, double from = 0.0) {
      constexpr double PACE = 0.02;
      return Progress((time - from) * PACE + 1.0);
    }

    // A word that comes at so much a step until coming, stays whole until
    // going, and then goes.
    float ComingAndGoing(double time, double coming, double pace,
                         double going) {
      if (time < coming) {
        return Progress(time * pace);
      }
      if (time < going) {
        return 1.0f;
      }
      return Going(time, going);
    }

    CarInput KeysOf(const Controls& controls) {
      return {
          .button = controls.IsHeld(Control::BUTTON),
          .left = controls.IsHeld(Control::LEFT),
          .right = controls.IsHeld(Control::RIGHT),
          .brake = controls.IsHeld(Control::BRAKE),
      };
    }

    bool IsViewPicked(const Controls& controls) {
      return std::ranges::any_of(VIEW_CONTROLS, [&](Control control) {
        return controls.IsPressed(control);
      });
    }

  }  // namespace

  RaceScreen::Word RaceScreen::WordOf(Failure failure) {
    switch (failure) {
      case Failure::TIME_OUT:
        return Word::TIME_OUT;
      case Failure::POWER_DOWN:
        return Word::POWER_DOWN;
      case Failure::FELL_OFF:
      case Failure::BELOW_GROUND:
        return Word::COURSE_OUT;
    }
  }

  RaceScreen::RaceScreen(const Course& course, const RaceSetup& setup,
                         std::uint64_t seed, Replay played, int view)
      : mode(setup.mode),
        isAttract(setup.isAttract),
        isLastCourse(setup.course.course == CoursesIn(setup.course.stage) - 1),
        retries(setup.retries),
        replay(std::move(played)),
        cars(LineUp(course, setup.power)),
        camera(course, cars.front().State(), Random(~seed), view),
        chance(seed + 1) {
    lastZoneAges.fill(LONG_AGO);
    if (mode == RaceMode::REPLAY) {
      replay.AddTo(replayed);
    } else {
      replay = {
          .machine = setup.machine,
          .steeringPercent = setup.steeringPercent,
          .strength = setup.strength,
      };
    }
    Random random(seed);
    machines.front() = setup.machine;
    // Original: 0x418697, in Course_Setup.
    for (std::size_t car = 1; car < machines.size(); ++car) {
      machines.at(car) = random.Below(MACHINES);
    }
    for (const Car& car : cars) {
      looks.emplace_back(course, car, random.Next());
    }
    dressing = DressCourse(course, random);
  }

  std::optional<RaceScreen::Event> RaceScreen::Advance(const Course& course,
                                                       const Controls& held) {
    bumps.clear();
    sounds = {};
    // A race is driven on with what is still held.
    isPressSpent = isPressSpent && phase != Phase::RACE &&
                   (held.IsHeld(Control::BUTTON) || held.IsHeld(Control::BACK));
    const Controls controls = isPressSpent ? Controls{} : held;
    if (held.IsHeld(Control::PAUSE) && phase != Phase::PAUSE &&
        phase != Phase::LEAVING) {
      StartPause();
      return std::nullopt;
    }
    if (phase != Phase::PAUSE) {
      lastMessage = std::exchange(message, std::nullopt);
      ++viewTicks;
      if (TakesView() && IsViewPicked(controls)) {
        viewTicks = 0;
      }
      doors.Advance();
    }
    if (isAttract && controls.IsPressed(Control::BUTTON) &&
        (phase == Phase::FLY_BY || phase == Phase::RACE ||
         phase == Phase::RESULTS)) {
      // Straight to the menu, as from a course demo. The original pauses.
      cars.front().LetGo();
      GoTo(Phase::CLOSING);
    }
    std::optional<Event> event;
    switch (phase) {
      case Phase::FLY_BY:
        FlyBy(course, controls);
        break;
      case Phase::RACE:
        Drive(course, controls);
        break;
      case Phase::PAUSE:
        event = Pause(controls);
        break;
      case Phase::LEAVING:
        event = Leave();
        break;
      case Phase::RESULTS:
        event = ShowResults(course, controls);
        break;
      case Phase::CLOSING:
        event = Close(course, controls);
        break;
      case Phase::FAILURE:
        event = Fail(controls);
        break;
      case Phase::GAME_OVER:
        event = ShowGameOver(course, controls);
        break;
    }
    if (phase == Phase::PAUSE) {
      // Everything waits. In the original the scenery goes on: its gates turn,
      // its searchlights sway and its sparks fly while the cars stand still.
      return event;
    }
    ++ticks;
    ++stepTicks;
    ++clockTicks;
    sparks.Advance();
    smoke.Advance(chance);
    const CarState& player = cars.front().State();
    // One without power, or on the ground, has the other smoke instead. When
    // only the time is up it is no wreck, and smokes on.
    const bool isWrecked =
        (phase == Phase::FAILURE || phase == Phase::GAME_OVER) &&
        failure != Failure::TIME_OUT;
    damageSmoke.Advance(player.pose, isWrecked ? 0.0f : DamageAt(player.power),
                        chance);
    ++ringAge;
    if (phase == Phase::RACE) {
      sounds.LoopEngine(cars.front().State());
      if (isLowOnPower) {
        sounds.LoopPowerWarning();
      }
    } else {
      isLowOnPower = false;
    }
    return event;
  }

  void RaceScreen::FlyBy(const Course& course, const Controls& controls) {
    constexpr double WORD_FROM = 100.0;
    constexpr double WORD_TO = 300.0;
    constexpr double WORD_PACE = 0.005;
    const double time = ScreenTimeAt(stepTicks);
    if (time > WORD_FROM) {
      message = {
          .word = Word::START,
          .progress =
              time >= WORD_TO ? 1.0f : Progress((time - WORD_FROM) * WORD_PACE),
      };
    }
    // The keys do nothing yet, and nobody bumps.
    AdvanceCars(course, {});
    Car& player = cars.front();
    camera.FlyBy(course, player.State(), controls, clockTicks);
    doors.Open(ScreenTimeAt(clockTicks));
    if (player.State().lap == 1) {
      player.Launch(course);
      player.TakeWheel(machines.front(), replay.steeringPercent,
                       replay.strength);
      camera.StartRace(course, player.State());
      GoTo(Phase::RACE);
    }
  }

  void RaceScreen::Drive(const Course& course, const Controls& controls) {
    constexpr double WORD_UNTIL = 40.0;
    constexpr double WORD_PACE = 0.025;
    const double time = ScreenTimeAt(stepTicks);
    if (time < WORD_UNTIL) {
      message = {
          .word = Word::START,
          .progress = Progress(time * WORD_PACE + 1.0),
      };
    }
    // The tick of the press is lost to the race and to its replay. In a
    // replay it is the player's own press, not a recorded one.
    if (controls.IsPressed(Control::BACK) ||
        (mode == RaceMode::REPLAY && controls.IsPressed(Control::BUTTON))) {
      StartPause();
      return;
    }
    ++raceTicks;
    CarInput input = NextInput(controls);
    // Nothing pushes it any more when the time is up.
    input.button = input.button && clock.TimeLeft(course) > 0.0;
    AdvanceCars(course, input);
    BumpPlayer(course);
    const CarState& player = cars.front().State();
    if (mode == RaceMode::REPLAY) {
      camera.ShowReplay(course, player);
    } else {
      camera.Drive(course, player, controls, clockTicks);
    }
    Warn(course);
    CheckEndings(course);
  }

  CarInput RaceScreen::NextInput(const Controls& controls) {
    if (mode != RaceMode::REPLAY) {
      const CarInput input = KeysOf(controls);
      replay.ticks.push_back(input);
      input.AddTo(replayed);
      return input;
    }
    if (IsPlayedOut()) {
      // What the original fills the unused ticks with. Original: 0x41ee60.
      return {.button = true, .left = true};
    }
    return replay.ticks.at(static_cast<std::size_t>(raceTicks) - 1);
  }

  // Original: 0x41ef90.
  bool RaceScreen::IsPlayedOut() const {
    return static_cast<std::size_t>(raceTicks) > replay.ticks.size();
  }

  void RaceScreen::CheckEndings(const Course& course) {
    constexpr double SECONDS_PAST = 2.0;
    const CarState& player = cars.front().State();
    // In the original's order: where more than one applies, the last wins.
    std::optional<Failure> failed;
    if (!player.isOnCourse) {
      failed = Failure::FELL_OFF;
    }
    if (clock.TimeLeft(course) < -SECONDS_PAST) {
      failed = Failure::TIME_OUT;
    }
    if (player.power < 0.0f) {
      failed = Failure::POWER_DOWN;
    }
    if (player.pose.position.y < 0.0f) {
      failed = Failure::BELOW_GROUND;
    }
    // A replay is over with its last key too, wherever the car is.
    if (player.lap > course.laps ||
        (mode == RaceMode::REPLAY && IsPlayedOut())) {
      Finish(course);
      return;
    }
    // Every tick but the last.
    clock.Tick(player.lap);
    if (failed) {
      failure = *failed;
      endingStep = EndingStep::WORD;
      GoTo(Phase::FAILURE);
      if (failure == Failure::POWER_DOWN) {
        StartRing(player.pose);
      } else if (failure == Failure::BELOW_GROUND) {
        StartRingOnGround(player.pose.position);
      }
    }
  }

  void RaceScreen::Finish(const Course& course) {
    bestLap = clock.BestLap(course);
    if (mode != RaceMode::REPLAY) {
      replay.seconds = clock.Time();
    }
    cars.front().LetGo();
    finishingPlace = PlaceInRace(course);
    isDeclining = false;
    resultStep = ResultStep::GOAL;
    GoTo(Phase::RESULTS);
  }

  void RaceScreen::StartPause() {
    pausedPhase = phase;
    phase = Phase::PAUSE;
    pauseTicks = 0;
    isLowOnPower = false;
    sounds.Start(Sound::CONFIRM);
    HoldPicture();
  }

  void RaceScreen::HoldPicture() {
    StandStill();
    camera.Stay();
    doors.Stay();
    lastMessage = message;
  }

  std::optional<RaceScreen::Event> RaceScreen::Pause(const Controls& controls) {
    ++pauseTicks;
    HoldPicture();
    std::optional<Event> event;
    if (controls.IsPressed(Control::BUTTON) ||
        controls.IsPressed(Control::BACK)) {
      sounds.Start(Sound::CONFIRM);
      if (isLeaving) {
        phase = Phase::LEAVING;
        clockTicks = 0;
        message.reset();
        isBehindDoors = doors.AreShown();
        if (pausedPhase == Phase::RESULTS) {
          // The race is finished, so its times count.
          event = Event::RESULTS_TAKEN;
        }
      } else {
        phase = pausedPhase;
        isPressSpent = true;
      }
    }
    if (controls.IsPressed(Control::RIGHT)) {
      sounds.Start(Sound::CURSOR);
      isLeaving = !isLeaving;
    }
    if (controls.IsPressed(Control::LEFT)) {
      sounds.Start(Sound::CURSOR);
      isLeaving = !isLeaving;
    }
    return event;
  }

  std::optional<RaceScreen::Event> RaceScreen::Leave() {
    constexpr double DOORS_FROM = 100.0;
    constexpr double LENGTH = 200.0;
    StandStill();
    camera.ShowPowerDown(cars.front().State(), clockTicks);
    const double time = ScreenTimeAt(clockTicks);
    if (isBehindDoors) {
      doors.Shut();
    } else {
      CloseDoors(time, DOORS_FROM);
    }
    if (time > (isBehindDoors ? LENGTH - DOORS_FROM : LENGTH)) {
      // With its last race finished, a stage has its rank.
      const bool isStageDone = isLastCourse && (pausedPhase == Phase::RESULTS ||
                                                pausedPhase == Phase::CLOSING);
      return isStageDone ? Event::FINISHED : Event::QUIT;
    }
    return std::nullopt;
  }

  std::optional<RaceScreen::Event> RaceScreen::ShowResults(
      const Course& course, const Controls& controls) {
    // The keys still make every car lean.
    AdvanceCars(course, KeysOf(controls));
    BumpPlayer(course);
    camera.ShowResults(cars.front().State());
    if (resultStep == ResultStep::TAKEN) {
      GoTo(Phase::CLOSING);
      return Event::RESULTS_TAKEN;
    }
    return StepResults(controls);
  }

  std::optional<RaceScreen::Event> RaceScreen::StepResults(
      const Controls& controls) {
    constexpr double FIRST_PRESS = 10.0;
    constexpr double PATIENCE = 500.0;
    const double time = ScreenTimeAt(stepTicks);
    const bool goesOn =
        time > FIRST_PRESS &&
        (controls.IsPressed(Control::BUTTON) || time > PATIENCE);
    std::optional<ResultStep> next;
    std::optional<Event> event;
    switch (resultStep) {
      case ResultStep::GOAL: {
        constexpr double LENGTH = 250.0;
        message = {
            .word = Word::GOAL,
            .progress = ComingAndGoing(time, 80.0, 0.0125, 150.0),
        };
        if (time > LENGTH) {
          next = ResultStep::FIGURES;
        }
        break;
      }
      case ResultStep::FIGURES:
        if (goesOn) {
          next = mode == RaceMode::REPLAY ? ResultStep::TAKEN
                                          : ResultStep::REPLAY_QUESTION;
        }
        break;
      case ResultStep::REPLAY_QUESTION:
        if (controls.IsPressed(Control::LEFT) ||
            controls.IsPressed(Control::RIGHT)) {
          sounds.Start(Sound::CURSOR);
        }
        if (controls.IsPressed(Control::LEFT) !=
            controls.IsPressed(Control::RIGHT)) {
          isDeclining = !isDeclining;
        }
        // Left alone, the question saves too. Original: 0x412142.
        if (goesOn) {
          sounds.Start(Sound::CONFIRM);
          next = AfterQuestion();
          if (!isDeclining) {
            event = Event::REPLAY_SAVED;
          }
        }
        break;
      case ResultStep::NEXT_COURSE:
      case ResultStep::TAKEN:
        if (goesOn) {
          next = ResultStep::TAKEN;
        }
        break;
      case ResultStep::CONGRATULATION: {
        constexpr double LENGTH = 550.0;
        message = {
            .word = Word::CONGRATULATION,
            .progress =
                ComingAndGoing(time, 300.0, 0.0033333333333333335, 450.0),
        };
        if (time > LENGTH) {
          next = ResultStep::TAKEN;
        }
        break;
      }
    }
    if (next) {
      resultStep = *next;
      Restart();
    }
    return event;
  }

  RaceScreen::ResultStep RaceScreen::AfterQuestion() const {
    if (mode != RaceMode::RACING) {
      return ResultStep::TAKEN;
    }
    return isLastCourse ? ResultStep::CONGRATULATION : ResultStep::NEXT_COURSE;
  }

  std::optional<RaceScreen::Event> RaceScreen::Close(const Course& course,
                                                     const Controls& controls) {
    constexpr double LENGTH = 100.0;
    // On without bumps.
    AdvanceCars(course, KeysOf(controls));
    camera.ShowResults(cars.front().State());
    const double time = ScreenTimeAt(clockTicks);
    CloseDoors(time, 0.0);
    if (time > LENGTH) {
      return Event::FINISHED;
    }
    return std::nullopt;
  }

  std::optional<RaceScreen::Event> RaceScreen::Fail(const Controls& controls) {
    constexpr double COMING = 100.0;
    constexpr double PACE = 0.01;
    constexpr double PATIENCE = 300.0;
    constexpr double TO_GAME_OVER = 50.0;
    constexpr double DOORS_FROM = 50.0;
    constexpr double CLOSED = 150.0;
    if (failure == Failure::FELL_OFF || failure == Failure::BELOW_GROUND) {
      Fall();
    } else {
      StandStill();
    }
    ++failureTicks;
    if (failure == Failure::POWER_DOWN) {
      smoke.Puff(cars.front().State().pose.position);
    }
    ShowFailure();
    const Word word = WordOf(failure);
    const double time = ScreenTimeAt(stepTicks);
    switch (endingStep) {
      case EndingStep::WORD:
        message = {.word = word, .progress = Progress(time * PACE)};
        if (time > COMING) {
          endingStep = EndingStep::WAITING;
          Restart();
        }
        break;
      case EndingStep::WAITING:
        message = {.word = word, .progress = 1.0f};
        if (controls.IsPressed(Control::BUTTON) || time > PATIENCE) {
          // Only Racing uses them up.
          endingStep =
              retries < 1 ? EndingStep::TO_GAME_OVER : EndingStep::CLOSING;
          Restart();
          if (failure == Failure::POWER_DOWN &&
              endingStep == EndingStep::CLOSING) {
            // Only here the original starts the screen's clock again too, and
            // with it the camera's circle. Original: 0x412751.
            clockTicks = 0;
            camera.Cut();
          }
        }
        break;
      case EndingStep::CLOSING:
        message = {.word = word, .progress = Going(time)};
        CloseDoors(time, DOORS_FROM);
        if (time > CLOSED) {
          return Event::FAILED;
        }
        break;
      case EndingStep::TO_GAME_OVER:
        message = {.word = word, .progress = Going(time)};
        if (time > TO_GAME_OVER) {
          endingStep = EndingStep::WORD;
          GoTo(Phase::GAME_OVER);
        }
        break;
    }
    return std::nullopt;
  }

  void RaceScreen::ShowFailure() {
    // While the car is higher than this, the camera only looks after it.
    constexpr float HIGH = 500.0f;
    const CarState& player = cars.front().State();
    switch (failure) {
      case Failure::FELL_OFF:
        if (player.pose.position.y > HIGH &&
            (endingStep == EndingStep::WORD ||
             endingStep == EndingStep::WAITING)) {
          camera.LookAfter(player);
        } else {
          camera.ShowFall(player, clockTicks);
        }
        break;
      case Failure::BELOW_GROUND:
        camera.ShowFall(player, clockTicks);
        break;
      case Failure::TIME_OUT:
        camera.ShowTimeOut(player, clockTicks);
        break;
      case Failure::POWER_DOWN:
        camera.ShowPowerDown(player, clockTicks);
        break;
    }
  }

  std::optional<RaceScreen::Event> RaceScreen::ShowGameOver(
      const Course& course, const Controls& controls) {
    constexpr double COMING = 100.0;
    constexpr double PACE = 0.01;
    constexpr double PATIENCE = 300.0;
    constexpr double DOORS_FROM = 50.0;
    constexpr double CLOSED = 150.0;
    StandStill();
    camera.ShowGameOver(course, clockTicks);
    const double time = ScreenTimeAt(stepTicks);
    switch (endingStep) {
      case EndingStep::WORD:
        message = {.word = Word::GAME_OVER, .progress = Progress(time * PACE)};
        if (time > COMING) {
          endingStep = EndingStep::WAITING;
          Restart();
        }
        break;
      case EndingStep::WAITING: {
        message = {.word = Word::GAME_OVER, .progress = 1.0f};
        // Held in this tick and the one before, unlike everywhere else,
        // where a fresh press is needed: so it is in the original.
        const bool isHeld = controls.IsHeld(Control::BUTTON) &&
                            !controls.IsPressed(Control::BUTTON);
        if (isHeld || time > PATIENCE) {
          endingStep = EndingStep::CLOSING;
          Restart();
        }
        break;
      }
      case EndingStep::CLOSING:
      case EndingStep::TO_GAME_OVER:
        message = {.word = Word::GAME_OVER, .progress = Going(time)};
        CloseDoors(time, DOORS_FROM);
        if (time > CLOSED) {
          return Event::GAME_OVER;
        }
        break;
    }
    return std::nullopt;
  }

  void RaceScreen::AdvanceCars(const Course& course, const CarInput& input) {
    KeepZoneAges();
    for (std::size_t car = 0; car < cars.size(); ++car) {
      // The others take the player's keys too, as in the original: they
      // only make them lean, and a bit of difference in how they go.
      const CarEvents events = cars.at(car).Advance(course, input);
      if (car == 0) {
        sounds.Start(events);
        ThrowSparks(events);
      }
      looks.at(car).Advance(course, cars.at(car), clockTicks);
      rushes.at(car).Follow(Length(cars.at(car).State().velocity));
    }
  }

  void RaceScreen::BumpPlayer(const Course& course) {
    Car& player = cars.front();
    for (std::size_t car = 1; car < cars.size(); ++car) {
      if (const auto bump = player.PushedBy(course, cars.at(car))) {
        bumps.push_back(*bump);
        sounds.StartCrash(
            PanTowards(bump->toOther, player.State().pose.orientation));
        ThrowSparks(*bump);
      }
    }
  }

  void RaceScreen::ThrowSparks(const CarEvents& events) {
    constexpr int COUNT = 4;
    if (events.hit != WallHit::NONE) {
      sparks.Throw(events.sparksFrom, COUNT, chance);
    }
  }

  void RaceScreen::ThrowSparks(const game::Bump& bump) {
    constexpr int COUNT = 5;
    constexpr float AWAY = 20.0f;
    const math::Vector3 towards =
        ToLocal(bump.toOther, cars.front().State().pose.orientation);
    sparks.Throw(AWAY / bump.distance * towards, COUNT, chance);
  }

  void RaceScreen::Warn(const Course& course) {
    constexpr float LOW_POWER = 10.0f;
    constexpr int LAST_SECONDS = 16;
    isLowOnPower = isLowOnPower || cars.front().State().power < LOW_POWER;
    // Cut off towards 0, so the last second goes on until 1 past the limit.
    const int seconds = static_cast<int>(clock.TimeLeft(course));
    if (seconds >= 0 && seconds < LAST_SECONDS && seconds != secondsLeft) {
      sounds.Start(Sound::TIME_WARNING);
    }
    secondsLeft = seconds;
  }

  void RaceScreen::StartRing(const math::Pose& pose) {
    sounds.Start(Sound::EXPLOSION);
    ring = pose;
    ringAge = 0;
  }

  void RaceScreen::Fall() {
    // The car lies on the ground from the tick after it got below it.
    constexpr float BELOW = -1.0f;
    Car& player = cars.front();
    const math::Vector3 before = player.State().pose.position;
    if (before.y < BELOW) {
      StartRingOnGround(before);
    }
    player.Fall();
    const math::Vector3 place = player.State().pose.position;
    if (place.y < 10.0f) {
      smoke.Puff(place);
    }
    looks.front().Fall(player);
    KeepZoneAges();
    // Nothing goes past the player any more, and the others stand still.
    rushes.front().Follow(0.0f);
    for (std::size_t car = 1; car < looks.size(); ++car) {
      looks.at(car).Stay();
      rushes.at(car).Stay();
    }
  }

  void RaceScreen::StartRingOnGround(const math::Vector3& place) {
    constexpr float HEIGHT = 5.0f;
    StartRing({
        .position =
            {
                .x = place.x,
                .y = HEIGHT,
                .z = place.z,
            },
    });
  }

  int RaceScreen::ZoneAge(std::size_t car) const {
    const int age = cars.at(car).State().zone.age;
    return car == 0 ? age + failureTicks : age;
  }

  void RaceScreen::KeepZoneAges() {
    for (std::size_t car = 0; car < cars.size(); ++car) {
      lastZoneAges.at(car) = ZoneAge(car);
    }
  }

  void RaceScreen::StandStill() {
    KeepZoneAges();
    for (Rush& rush : rushes) {
      rush.Stay();
    }
    for (CarLook& look : looks) {
      look.Stay();
    }
  }

  void RaceScreen::CloseDoors(double time, double from) {
    if (time >= from) {
      doors.Close(time - from);
    }
  }

  void RaceScreen::GoTo(Phase next) {
    phase = next;
    stepTicks = 0;
    clockTicks = 0;
  }

  void RaceScreen::Restart() {
    stepTicks = 0;
  }

  int RaceScreen::Ticks() const {
    return ticks;
  }

  double RaceScreen::ScreenTime() const {
    return ScreenTimeAt(clockTicks);
  }

  double RaceScreen::PauseTime() const {
    return ScreenTimeAt(pauseTicks);
  }

  bool RaceScreen::TakesBack() const {
    return phase == Phase::RACE || phase == Phase::PAUSE;
  }

  RaceScreen::Phase RaceScreen::CurrentPhase() const {
    return phase;
  }

  int RaceScreen::PickedView() const {
    return camera.PickedView();
  }

  bool RaceScreen::IsPlayersCamera() const {
    return camera.IsPlayers();
  }

  bool RaceScreen::TakesView() const {
    return mode != RaceMode::REPLAY &&
           (phase == Phase::FLY_BY || phase == Phase::RACE);
  }

  std::optional<int> RaceScreen::ViewShown() const {
    constexpr int SHOWN_FOR = 45;
    return viewTicks < SHOWN_FOR && TakesView() ? std::optional(PickedView())
                                                : std::nullopt;
  }

  bool RaceScreen::IsFlyingBy() const {
    return phase == Phase::FLY_BY;
  }

  RaceScreen::Failure RaceScreen::FailureOf() const {
    return failure;
  }

  RaceScreen::EndingStep RaceScreen::CurrentEndingStep() const {
    return endingStep;
  }

  RaceScreen::ResultStep RaceScreen::CurrentResultStep() const {
    return resultStep;
  }

  int RaceScreen::RaceTicks() const {
    return raceTicks;
  }

  const RaceClock& RaceScreen::Clock() const {
    return clock;
  }

  double RaceScreen::BestLap() const {
    return bestLap;
  }

  const Replay& RaceScreen::RaceReplay() const {
    return replay;
  }

  int RaceScreen::FinishingPlace() const {
    return finishingPlace;
  }

  bool RaceScreen::IsLeaving() const {
    return isLeaving;
  }

  bool RaceScreen::IsDeclining() const {
    return isDeclining;
  }

  std::optional<RaceScreen::Message> RaceScreen::MessageShown(
      float part) const {
    if (phase == Phase::PAUSE) {
      return std::nullopt;
    }
    std::optional<Message> shown = message;
    if (shown && lastMessage && shown->word == lastMessage->word) {
      shown->progress = lastMessage->progress +
                        part * (shown->progress - lastMessage->progress);
    }
    return shown;
  }

  const std::vector<Car>& RaceScreen::Cars() const {
    return cars;
  }

  const Car& RaceScreen::PlayersCar() const {
    return cars.front();
  }

  int RaceScreen::PlaceInRace(const Course& course) const {
    return game::PlaceInRace(course, cars);
  }

  const Motion& RaceScreen::Camera() const {
    return camera.Place();
  }

  const Doors& RaceScreen::DoorsAhead() const {
    return doors;
  }

  CarPicture RaceScreen::PictureOfCar(float part) const {
    return looks.front().At(part);
  }

  CarPicture RaceScreen::PictureOf(int car, float part) const {
    return looks.at(static_cast<std::size_t>(car)).At(part);
  }

  int RaceScreen::MachineOf(int car) const {
    return machines.at(static_cast<std::size_t>(car));
  }

  const std::vector<game::Bump>& RaceScreen::Bumps() const {
    return bumps;
  }

  int RaceScreen::SegmentOf(int car) const {
    return cars.at(static_cast<std::size_t>(car)).State().place.segment;
  }

  float RaceScreen::RoomBeside(const Course& course, int car) const {
    return game::RoomBeside(
        course, cars.at(static_cast<std::size_t>(car)).State().place);
  }

  std::optional<RaceScreen::ZoneShown> RaceScreen::ZoneOn(const Course& course,
                                                          int car,
                                                          float part) const {
    if (car == 0 && ring) {
      // The ring takes its place.
      return std::nullopt;
    }
    const auto index = static_cast<std::size_t>(car);
    const ZoneEffect& zone = cars.at(index).State().zone;
    const bool isRamp = zone.kind == ZoneKind::RAMP;
    float life = isRamp ? 50.0f : 24.0f;
    if (isRamp && car == 0) {
      life = course.zones.at(static_cast<std::size_t>(zone.ramp)).flight.ticks;
    }
    // Another zone, or the same one again, begins anew.
    const int now = ZoneAge(index);
    const int last = std::min(lastZoneAges.at(index), now);
    const float age =
        static_cast<float>(last) + part * static_cast<float>(now - last);
    if (age >= life) {
      return std::nullopt;
    }
    return ZoneShown{.kind = zone.kind, .progress = age / life};
  }

  std::optional<RaceScreen::RingShown> RaceScreen::RingAround(
      float part) const {
    constexpr float FIRST = 20.0f;
    constexpr float LIFE = 50.0f;
    const float age = TicksAt(ringAge, part);
    if (!ring || age >= LIFE) {
      return std::nullopt;
    }
    return RingShown{
        .pose = *ring,
        .progress = age < FIRST ? age / FIRST : (age - FIRST) / (LIFE - FIRST),
    };
  }

  const TickSounds& RaceScreen::Sounds() const {
    return sounds;
  }

  float RaceScreen::RushOf(int car, float part) const {
    return rushes.at(static_cast<std::size_t>(car)).At(part);
  }

  const Sparks& RaceScreen::SparksOff() const {
    return sparks;
  }

  const Smoke& RaceScreen::SmokeOver() const {
    return smoke;
  }

  const DamageSmoke& RaceScreen::SmokeBehind() const {
    return damageSmoke;
  }

  const CourseDressing& RaceScreen::Dressing() const {
    return dressing;
  }

  void RaceScreen::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(static_cast<int>(mode));
    fingerprint.Add(isAttract);
    fingerprint.Add(isLastCourse);
    fingerprint.Add(retries);
    fingerprint.Add(ticks);
    fingerprint.Add(static_cast<int>(phase));
    fingerprint.Add(static_cast<int>(pausedPhase));
    fingerprint.Add(isPressSpent);
    fingerprint.Add(isBehindDoors);
    fingerprint.Add(static_cast<int>(failure));
    fingerprint.Add(static_cast<int>(endingStep));
    fingerprint.Add(static_cast<int>(resultStep));
    fingerprint.Add(stepTicks);
    fingerprint.Add(clockTicks);
    fingerprint.Add(raceTicks);
    clock.AddTo(fingerprint);
    fingerprint.Add(replayed.Value());
    fingerprint.Add(bestLap);
    fingerprint.Add(finishingPlace);
    fingerprint.Add(isLeaving);
    fingerprint.Add(isDeclining);
    for (const Car& car : cars) {
      car.AddTo(fingerprint);
    }
    for (const CarLook& look : looks) {
      look.AddTo(fingerprint);
    }
    for (const int machine : machines) {
      fingerprint.Add(machine);
    }
    camera.AddTo(fingerprint);
    doors.AddTo(fingerprint);
    dressing.AddTo(fingerprint);
  }

}  // namespace ace::game
