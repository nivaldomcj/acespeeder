#pragma once

#include "game/base/Controls.hpp"
#include "game/base/Fingerprint.hpp"
#include "game/base/Motion.hpp"
#include "game/base/Random.hpp"
#include "game/camera/RaceCamera.hpp"
#include "game/car/Car.hpp"
#include "game/car/CarLook.hpp"
#include "game/car/CarPicture.hpp"
#include "game/car/Grid.hpp"
#include "game/car/Walls.hpp"
#include "game/course/Course.hpp"
#include "game/course/CourseDressing.hpp"
#include "game/course/RaceSetup.hpp"
#include "game/race/Particles.hpp"
#include "game/race/RaceClock.hpp"
#include "game/race/Replay.hpp"
#include "game/race/Rush.hpp"
#include "game/race/Sounds.hpp"
#include "game/screens/Doors.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace ace::game {

  // A race, or a replay of one, from the fly-by to the results or the game
  // over. In the fly-by all eight cars drive themselves from the grid until
  // the player's crosses the line; then the race, from a flying start, until
  // the last lap or a failure. Racing and Practice record the player's keys;
  // a replay drives the same race again with the recorded ones.
  // Original: 0x411870.
  class RaceScreen {
  public:
    // What the race is going through. Original: Race_Update's substates.
    enum class Phase : std::uint8_t {
      // 10.
      FLY_BY,
      // 20.
      RACE,
      // 100: back was pressed, or the player is away. Nothing moves, and it
      // goes on where it was.
      PAUSE,
      // 110: to the menu, from the pause.
      LEAVING,
      // 30: the car crossed the line for the last time.
      RESULTS,
      // 90: after the results, to what comes next.
      CLOSING,
      // 40, 42, 44 and 46.
      FAILURE,
      // 200: a failure with no retries left.
      GAME_OVER,
    };

    enum class Failure : std::uint8_t {
      // Off the course, falling: 40.
      FELL_OFF,
      // 2 seconds past the time limit: 42.
      TIME_OUT,
      // The power ran out: 44.
      POWER_DOWN,
      // Below height 0 in the world, falling: 46.
      BELOW_GROUND,
    };

    // The steps of a failure and of the game over. Original: param_1[0x1a].
    enum class EndingStep : std::uint8_t {
      // The word comes.
      WORD,
      // Until the button, or a while.
      WAITING,
      // To the menu, or to run the race again.
      CLOSING,
      // To the game over: no retries are left.
      TO_GAME_OVER,
    };

    // The steps of the results. Original: param_1[0x1a] in substate 30.
    enum class ResultStep : std::uint8_t {
      // The word Goal.
      GOAL,
      // The race's time, best lap and place.
      FIGURES,
      // Save Replay or Don't Save; not in a replay.
      REPLAY_QUESTION,
      // 'Try Next Stage!', in Racing.
      NEXT_COURSE,
      // The figures are taken, for one tick.
      TAKEN,
      // After a stage's sixth course, in Racing.
      CONGRATULATION,
    };

    // The big words of a race, in the order of their picture (info.bmp).
    enum class Word : std::uint8_t {
      START,
      COURSE_OUT,
      TIME_OUT,
      POWER_DOWN,
      GOAL,
      GAME_OVER,
      CONGRATULATION,
    };

    // A word on the screen, and how far along it is: it comes from 0 to 1,
    // stays at 1 and goes from 1 to 2, each word in a way of its own.
    // Original: 0x41e1e0 to 0x41eaa0.
    struct Message {
      Word word = Word::START;
      float progress = 0.0f;

      bool operator==(const Message&) const = default;
    };

    // What a tick tells the game, in the tick it happens.
    enum class Event : std::uint8_t {
      // Save Replay was chosen: the race just driven is to be kept. The
      // results go on.
      REPLAY_SAVED,
      // The results are done with: the race's times can be kept. The race
      // goes on closing, or is left.
      RESULTS_TAKEN,
      // The screen is over.
      FINISHED,
      // Over with a failure: to be run again in Racing.
      FAILED,
      // Over with a failure and no retries left.
      GAME_OVER,
      // Left from the pause.
      QUIT,
    };

    // What a zone of the road does to a machine, as it shows: how far along
    // it is, from 0 to 1.
    struct ZoneShown {
      ZoneKind kind = ZoneKind::BOOST;
      float progress = 0.0f;
    };

    // The ring around a machine that has lost its power, or has fallen to
    // the ground. It grows twice: how far along it is, from 0 to 1.
    struct RingShown {
      math::Pose pose;
      float progress = 0.0f;
    };

    // The word a failure shows.
    static Word WordOf(Failure failure);

    // seed: for what only shows, such as the machines the others show.
    // played: what to play back, in a replay; its machine is the setup's.
    // view: which of the four the player's camera starts with.
    RaceScreen(const Course& course, const RaceSetup& setup, std::uint64_t seed,
               Replay played = {}, int view = 1);

    std::optional<Event> Advance(const Course& course, const Controls& held);

    // Since the screen started, without its pauses.
    [[nodiscard]] int Ticks() const;
    // The screen's own clock, which starts again with most phases and stands
    // in a pause.
    // Original: 0x455250.
    [[nodiscard]] double ScreenTime() const;
    // The same kind of clock for the pause alone, since it began.
    [[nodiscard]] double PauseTime() const;
    [[nodiscard]] Phase CurrentPhase() const;
    // Whether Back does something: it pauses the race, or ends the pause.
    [[nodiscard]] bool TakesBack() const;
    [[nodiscard]] bool IsFlyingBy() const;
    // Which of the four views the player's camera has, from 0 for the
    // nearest.
    [[nodiscard]] int PickedView() const;
    // The same for a moment after the player has picked one, even if it was the
    // one before too, to say so on the screen.
    [[nodiscard]] std::optional<int> ViewShown() const;
    // Valid in a failure.
    [[nodiscard]] Failure FailureOf() const;
    [[nodiscard]] EndingStep CurrentEndingStep() const;
    [[nodiscard]] ResultStep CurrentResultStep() const;
    // Ticks driven since the flying start.
    [[nodiscard]] int RaceTicks() const;
    [[nodiscard]] const RaceClock& Clock() const;
    // The player's best lap, once the race is finished.
    [[nodiscard]] double BestLap() const;
    // The replay played back or, once the race is finished, the one of it.
    [[nodiscard]] const Replay& RaceReplay() const;
    // Where the player finished, from 1, once the race is finished.
    [[nodiscard]] int FinishingPlace() const;
    // Whether the pause's choice is Return Menu, and the results' one Don't
    // Save.
    [[nodiscard]] bool IsLeaving() const;
    [[nodiscard]] bool IsDeclining() const;
    // Part of the way (0 to 1) from the last tick but one to the last. None in
    // a pause.
    [[nodiscard]] std::optional<Message> MessageShown(float part = 1.0f) const;

    // The player's first.
    [[nodiscard]] const std::vector<Car>& Cars() const;
    [[nodiscard]] const Car& PlayersCar() const;
    // The player's, from 1. Original: 0x407280.
    [[nodiscard]] int PlaceInRace(const Course& course) const;
    [[nodiscard]] const Motion& Camera() const;
    // As RaceCamera's.
    [[nodiscard]] bool IsPlayersCamera() const;
    // They open in the fly-by and close in the end, whichever it is.
    [[nodiscard]] const Doors& DoorsAhead() const;
    // The player's car part of the way (0 to 1) to the last tick.
    [[nodiscard]] CarPicture PictureOfCar(float part) const;
    // The same for any car, the player's being car 0, and the machine it
    // shows, from 0.
    [[nodiscard]] CarPicture PictureOf(int car, float part) const;
    [[nodiscard]] int MachineOf(int car) const;
    // The segment of the course it is on.
    [[nodiscard]] int SegmentOf(int car) const;
    // How far the road goes on beside it (game::RoomBeside).
    [[nodiscard]] float RoomBeside(const Course& course, int car) const;
    // Those of the last tick.
    [[nodiscard]] const std::vector<game::Bump>& Bumps() const;
    [[nodiscard]] const TickSounds& Sounds() const;
    [[nodiscard]] std::optional<ZoneShown> ZoneOn(const Course& course, int car,
                                                  float part) const;
    [[nodiscard]] std::optional<RingShown> RingAround(float part) const;
    // How much faster than usual a car goes, from 0 to 1.
    [[nodiscard]] float RushOf(int car, float part) const;
    // The player's machine's.
    [[nodiscard]] const Sparks& SparksOff() const;
    [[nodiscard]] const Smoke& SmokeOver() const;
    // While it still drives.
    [[nodiscard]] const DamageSmoke& SmokeBehind() const;
    [[nodiscard]] const CourseDressing& Dressing() const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    void FlyBy(const Course& course, const Controls& controls);
    void Drive(const Course& course, const Controls& controls);
    // The player's keys in this race tick, which are recorded, or the
    // replay's.
    CarInput NextInput(const Controls& controls);
    // Whether the tick was one past the replay's last.
    [[nodiscard]] bool IsPlayedOut() const;
    // After a race tick: the last ending that applies, if any.
    void CheckEndings(const Course& course);
    void StartPause();
    // No part of the picture moves in this tick.
    void HoldPicture();
    std::optional<Event> Pause(const Controls& controls);
    std::optional<Event> Leave();
    std::optional<Event> ShowResults(const Course& course,
                                     const Controls& controls);
    std::optional<Event> StepResults(const Controls& controls);
    [[nodiscard]] ResultStep AfterQuestion() const;
    std::optional<Event> Close(const Course& course, const Controls& controls);
    std::optional<Event> Fail(const Controls& controls);
    std::optional<Event> ShowGameOver(const Course& course,
                                      const Controls& controls);
    // One tick of all eight, each followed by its look.
    void AdvanceCars(const Course& course, const CarInput& input);
    // The others that bump into the player's car.
    void BumpPlayer(const Course& course);
    // Sparks where the player's car hit something: at a wall where the car
    // worked out, at another car towards it, in the car's own directions.
    void ThrowSparks(const CarEvents& events);
    void ThrowSparks(const game::Bump& bump);
    // Warns of little power and of little time.
    void Warn(const Course& course);
    // With an explosion.
    void StartRing(const math::Pose& pose);
    void StartRingOnGround(const math::Vector3& place);
    // For how long what a zone did to a car shows: on the player's it goes on
    // through a failure, in which the cars themselves stand still.
    [[nodiscard]] int ZoneAge(std::size_t car) const;
    // Before the cars move, or when they don't.
    void KeepZoneAges();
    // The player's car falls; the others stand still.
    void Fall();
    // No car moves in this tick.
    void StandStill();
    // The camera of a failure.
    void ShowFailure();
    // They start to at that moment of the step's or the screen's clock.
    void CloseDoors(double time, double from);
    void Finish(const Course& course);
    void GoTo(Phase next);
    // Starts the step of a phase anew.
    void Restart();
    // Whether the player can pick a view now.
    [[nodiscard]] bool TakesView() const;

    RaceMode mode = RaceMode::RACING;
    bool isAttract = false;
    // Racing's last course of a stage.
    bool isLastCourse = false;
    int retries = 0;
    int ticks = 0;
    Phase phase = Phase::FLY_BY;
    // Where a pause goes on.
    Phase pausedPhase = Phase::FLY_BY;
    // Whether the press that ended the pause is still held: until it is let
    // go it does nothing else, also if a gamepad's button means something
    // else again.
    bool isPressSpent = false;
    // Whether the doors weren't open when the race was left: they go on from
    // where they are.
    bool isBehindDoors = false;
    Failure failure = Failure::FELL_OFF;
    EndingStep endingStep = EndingStep::WORD;
    ResultStep resultStep = ResultStep::GOAL;
    // Since the step began, and since the screen's own clock last started
    // again (in the original both go on by 1.65 a tick: param_1 + 0x1c and
    // 0x455250).
    int stepTicks = 0;
    int clockTicks = 0;
    int raceTicks = 0;
    RaceClock clock;
    Replay replay;
    // Of the replay's ticks so far: the whole replay would be too much to go
    // through for every state of the game.
    Fingerprint replayed;
    double bestLap = 0.0;
    int finishingPlace = 0;
    // The original keeps both in param_1[0x20].
    bool isLeaving = false;
    bool isDeclining = false;
    // What the last tick put on the screen, and the one before.
    std::optional<Message> message;
    std::optional<Message> lastMessage;
    std::vector<Car> cars;
    std::vector<CarLook> looks;
    // What each shows: the player's chosen one, the others' picked at
    // random. They drive as machine 7 until the player takes the wheel.
    std::array<int, CARS> machines{};
    RaceCamera camera;
    Doors doors;
    // What follows only shows or sounds: the game goes on without it.
    TickSounds sounds;
    // Until the race ends or pauses, also when the power comes back.
    bool isLowOnPower = false;
    // Whole seconds that were left in the last race tick.
    std::optional<int> secondsLeft;
    std::vector<game::Bump> bumps;
    // Each car's ZoneAge before the last tick.
    std::array<int, CARS> lastZoneAges{};
    std::optional<math::Pose> ring;
    int ringAge = 0;
    int failureTicks = 0;
    Sparks sparks;
    Smoke smoke;
    DamageSmoke damageSmoke;
    std::array<Rush, CARS> rushes;
    int pauseTicks = 0;
    // Since the player picked a view.
    int viewTicks = LONG_AGO;
    Random chance;
    CourseDressing dressing;
  };

}  // namespace ace::game
