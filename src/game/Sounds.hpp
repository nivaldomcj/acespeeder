#pragma once

#include "game/Car.hpp"
#include "game/CarState.hpp"
#include "game/Course.hpp"
#include "math/Orientation.hpp"
#include "math/Vector3.hpp"

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>

// What the game sounds like: it only says so, and goes on the same when
// nobody listens.
namespace ace::game {

  // The sound effects. Original: the slots of 0x45d8e0, but for the first,
  // a silent one.
  enum class Sound : std::uint8_t {
    // On a pad, a jump or a ramp.
    ZONE,
    EXPLOSION,
    CRASH,
    CURSOR,
    BACK,
    LAP,
    CONFIRM,
    // Loops, as the low power's warning does.
    ENGINE,
    TIME_WARNING,
    POWER_WARNING,
    LANDING,
    COUNT,
  };

  // How the engine sounds now: played at so many samples a second, and how
  // far to one side, in hundredths of a decibel that the other side loses.
  // Right is positive.
  struct EngineSound {
    int rate = 0;
    int pan = 0;

    bool operator==(const EngineSound&) const = default;
  };

  // What is heard from one tick to the next.
  class TickSounds {
  public:
    void Start(Sound sound) {
      started.set(static_cast<std::size_t>(sound));
    }
    // To one side, as an EngineSound's.
    void StartCrash(int pan) {
      Start(Sound::CRASH);
      crashPan = pan;
    }
    // What happened to the player's machine on the road in this tick.
    void Start(const Course& course, const CarState& car,
               const CarEvents& events);
    void LoopEngine(const CarState& car);
    void LoopPowerWarning() {
      isLowOnPower = true;
    }

    // A sound that still plays goes on and does not start again.
    [[nodiscard]] bool Starts(Sound sound) const {
      return started.test(static_cast<std::size_t>(sound));
    }
    // Valid when a crash starts.
    [[nodiscard]] int CrashPan() const {
      return crashPan;
    }
    // None: the engine is off.
    [[nodiscard]] const std::optional<EngineSound>& Engine() const {
      return engine;
    }
    [[nodiscard]] bool WarnsOfPower() const {
      return isLowOnPower;
    }

    bool operator==(const TickSounds&) const = default;

  private:
    std::bitset<static_cast<std::size_t>(Sound::COUNT)> started;
    int crashPan = 0;
    std::optional<EngineSound> engine;
    bool isLowOnPower = false;
  };

  // The pan of a crash against something in that direction from the player's
  // machine, whose orientation this is. It need not be one unit long.
  int PanTowards(const math::Vector3& direction,
                 const math::Orientation& machine);

  // The music that plays. A number that goes up with each start tells one
  // playing of a tune from the next, as each begins at its beginning.
  struct Tune {
    static constexpr int MENU = 0;
    // The course's music setting is added: 0 to 5.
    static constexpr int FIRST_COURSE = 1;
    static constexpr int CLOSING = 7;
    static constexpr int COUNT = 8;

    int number = MENU;
    int start = 0;

    bool operator==(const Tune&) const = default;
  };

}  // namespace ace::game
