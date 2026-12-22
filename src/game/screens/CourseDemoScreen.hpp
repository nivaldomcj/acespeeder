#pragma once

#include "game/base/Controls.hpp"
#include "game/base/Fingerprint.hpp"
#include "game/base/Motion.hpp"
#include "game/camera/PlayersCamera.hpp"
#include "game/car/Car.hpp"
#include "game/course/Course.hpp"
#include "game/course/CourseDressing.hpp"
#include "game/race/Sounds.hpp"
#include "game/screens/Doors.hpp"
#include "game/screens/Props.hpp"
#include "math/space/Pose.hpp"
#include "math/space/Vector3.hpp"

#include <cstdint>
#include <optional>

namespace ace::game {

  // Shows a course while the menu is left alone, with the game's credits. The
  // camera follows a machine that drives itself round it, which is never
  // seen. Original: 0x415ef0.
  class CourseDemoScreen {
  public:
    // Original: 10 to 50.
    enum class Part : std::uint8_t {
      // Over the open ground, without the course.
      FLIGHT,
      // Round the course.
      DRIVE,
      // Around the sign over the start line.
      SIGN,
      // On with the sign, alone in a tunnel.
      TUNNEL,
      // The player wants to leave.
      CLOSING,
    };

    // The credits that come and go during the flight.
    enum class Credit : std::uint8_t { DIRECTOR, GRAPHICS, SOUND, MUSIC };

    // seed: for what only shows.
    explicit CourseDemoScreen(const Course& course, std::uint64_t seed = 1);

    // Returns true in the tick it is over.
    bool Advance(const Course& course, const Controls& controls);

    [[nodiscard]] int Ticks() const;
    [[nodiscard]] Part CurrentPart() const;
    // What the last tick showed. In the tick in which one part leads to the
    // next, that is still the first one.
    [[nodiscard]] Part ShownPart() const;
    [[nodiscard]] std::optional<Credit> CreditShown() const;
    // The game's name, which shines at the end of the flight: how far along
    // it is, from 0 to 1, part of the way to the last tick.
    [[nodiscard]] std::optional<float> NameShown(float tickPart) const;
    [[nodiscard]] const Motion& Camera() const;
    [[nodiscard]] const Car& PlayersCar() const;
    // The start sign is here from the moment it turns; before, it stands
    // where it does in a race.
    [[nodiscard]] const Props& Models() const;
    [[nodiscard]] const Doors& DoorsAhead() const;
    [[nodiscard]] const CourseDressing& Dressing() const;
    // The machine's, as in a race but for the engine's.
    [[nodiscard]] const TickSounds& Sounds() const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    // One camera goes on where it was; from one to another is a cut.
    enum class View : std::uint8_t { NONE, FLIGHT, PLAYER, SIGN };

    void GoTo(Part next);
    void Show(View next, const math::Pose& place);
    void Drive(const Course& course, const Controls& controls);
    void ShowTunnel(double time);

    int ticks = 0;
    Part part = Part::FLIGHT;
    Part shown = Part::FLIGHT;
    // Since the part began.
    int partTicks = 0;
    Car car;
    PlayersCamera playersCamera;
    // How long that one has swayed.
    int swayTicks = 0;
    View view = View::NONE;
    Motion camera;
    // Where the sign stands, and where it has turned to.
    math::Pose signPlace;
    std::optional<math::Pose> turnedSign;
    math::Vector3 tunnelPlace;
    Props props;
    Doors doors;
    CourseDressing dressing;
    // Nothing depends on them.
    TickSounds sounds;
  };

}  // namespace ace::game
