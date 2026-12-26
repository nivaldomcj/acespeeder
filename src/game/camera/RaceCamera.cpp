#include "game/camera/RaceCamera.hpp"

#include "game/camera/RaceCameras.hpp"
#include "math/space/Orientation.hpp"

namespace ace::game {

  RaceCamera::RaceCamera(const Course& course, const CarState& car,
                         const Random& random, int view)
      : players(car, view),
        replay(random),
        place(FlyByCamera(course, car.pose, 0)) {}

  void RaceCamera::FlyBy(const Course& course, const CarState& car,
                         const Controls& controls, int ticks) {
    players.PickView(controls);
    Show(Kind::DRIVEN, FlyByCamera(course, car.pose, ticks));
  }

  void RaceCamera::StartRace(const Course& course, const CarState& car) {
    players.GoOnFrom(place.Now(), car);
    replay.Start(course, car);
  }

  void RaceCamera::Drive(const Course& course, const CarState& car,
                         const Controls& controls, int ticks) {
    players.Advance(course, car, controls, ticks);
    Show(Kind::DRIVEN, players.Place());
  }

  void RaceCamera::ShowReplay(const Course& course, const CarState& car) {
    if (replay.Advance(course, car)) {
      Cut();
    }
    Show(Kind::REPLAY, replay.Place());
  }

  void RaceCamera::ShowResults(const CarState& car) {
    Show(Kind::RESULTS, ResultsCamera(car.pose, resultsTicks));
    ++resultsTicks;
  }

  void RaceCamera::LookAfter(const CarState& car) {
    const math::Vector3 from = place.Now().position;
    Show(Kind::LOOKING_AFTER,
         {
             .position = from,
             .orientation = math::Facing(from, car.pose.position),
         });
  }

  void RaceCamera::ShowFall(const CarState& car, int ticks) {
    Show(Kind::FALL, FallCamera(car.pose, ticks));
  }

  void RaceCamera::ShowTimeOut(const CarState& car, int ticks) {
    Show(Kind::TIME_OUT, TimeOutCamera(car.pose, ticks));
  }

  void RaceCamera::ShowPowerDown(const CarState& car, int ticks) {
    Show(Kind::POWER_DOWN, PowerDownCamera(car.pose, ticks));
  }

  void RaceCamera::ShowGameOver(const Course& course, int ticks) {
    Show(Kind::GAME_OVER, GameOverCamera(course, place.Now().position, ticks));
  }

  void RaceCamera::Stay() {
    place.MoveTo(place.Now());
  }

  void RaceCamera::Cut() {
    kind.reset();
  }

  void RaceCamera::Show(Kind next, const math::Pose& pose) {
    if (next == kind) {
      place.MoveTo(pose);
    } else {
      place.JumpTo(pose);
    }
    kind = next;
  }

  int RaceCamera::PickedView() const {
    return players.PickedView();
  }

  bool RaceCamera::IsPlayers() const {
    return kind == Kind::DRIVEN || kind == Kind::LOOKING_AFTER;
  }

  const Motion& RaceCamera::Place() const {
    return place;
  }

  void RaceCamera::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(kind ? static_cast<int>(*kind) : -1);
    players.AddTo(fingerprint);
    replay.AddTo(fingerprint);
    fingerprint.Add(resultsTicks);
    place.AddTo(fingerprint);
  }

}  // namespace ace::game
