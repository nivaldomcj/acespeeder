#pragma once

#include "game/base/Controls.hpp"
#include "game/base/Fingerprint.hpp"
#include "game/base/Motion.hpp"
#include "game/base/Random.hpp"
#include "game/camera/PlayersCamera.hpp"
#include "game/camera/ReplayCamera.hpp"
#include "game/car/CarState.hpp"
#include "game/course/Course.hpp"
#include "math/space/Pose.hpp"

#include <cstdint>
#include <optional>

namespace ace::game {

  // The camera of a race, which changes with what the race is going through.
  // Each tick calls one of these, once the cars have moved; ticks: on the
  // screen's clock, which starts again with each phase of the race. It shows
  // the race and decides nothing in it.
  class RaceCamera {
  public:
    // random: for the shots of a replay. view: the player's, as
    // PlayersCamera's.
    RaceCamera(const Course& course, const CarState& car, const Random& random,
               int view);

    // The player can pick a view already; it shows after the flying start.
    void FlyBy(const Course& course, const CarState& car,
               const Controls& controls, int ticks);
    // The flying start, in the fly-by's last tick: the player's camera goes
    // on from where this one is, and a replay gets its first shot.
    void StartRace(const Course& course, const CarState& car);
    void Drive(const Course& course, const CarState& car,
               const Controls& controls, int ticks);
    void ShowReplay(const Course& course, const CarState& car);
    // The results, and what closes them.
    void ShowResults(const CarState& car);
    // Stays where it is and looks after a falling car. Original: 0x4027e0.
    void LookAfter(const CarState& car);
    void ShowFall(const CarState& car, int ticks);
    void ShowTimeOut(const CarState& car, int ticks);
    void ShowPowerDown(const CarState& car, int ticks);
    void ShowGameOver(const Course& course, int ticks);
    // Nothing moves.
    void Stay();
    // The next picture is a new one, whatever it shows.
    void Cut();

    [[nodiscard]] const Motion& Place() const;
    // Whether it follows the player's machine as in a race: in the fly-by, the
    // race itself, and while it stays behind and looks after a falling car.
    // None of these cuts to the next.
    [[nodiscard]] bool IsPlayers() const;
    // The player's, as PlayersCamera's.
    [[nodiscard]] int PickedView() const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    // One after another, the pictures of the same kind show it moving on;
    // from one kind to another they cut.
    enum class Kind : std::uint8_t {
      // The fly-by and the player's: one goes over into the other.
      DRIVEN,
      REPLAY,
      RESULTS,
      LOOKING_AFTER,
      FALL,
      TIME_OUT,
      POWER_DOWN,
      GAME_OVER,
    };
    void Show(Kind next, const math::Pose& pose);

    // None after a cut.
    std::optional<Kind> kind = Kind::DRIVEN;
    PlayersCamera players;
    ReplayCamera replay;
    // Since the results came. The original's circle goes on from where it
    // was in the last race.
    int resultsTicks = 0;
    Motion place;
  };

}  // namespace ace::game
