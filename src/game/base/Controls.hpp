#pragma once

#include "game/base/Fingerprint.hpp"

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <initializer_list>

namespace ace::game {

  // What a player can do, whatever the device. Original: 0x452730.
  enum class Control : std::uint8_t {
    UP,
    DOWN,
    RIGHT,
    LEFT,
    // Confirms in the menus and drives in a race.
    BUTTON,
    // Goes back in the menus and pauses a race.
    BACK,
    // The four distances of the race's camera, nearest first.
    VIEW_1,
    VIEW_2,
    VIEW_3,
    VIEW_4,
    // Slows down in a race. Not one of the original's.
    BRAKE,
    // Pauses a race, whatever it is going through, and never ends a pause. No
    // key has it: it is for when the player is away. Not one of the original's.
    PAUSE,
    COUNT,
  };

  constexpr std::array VIEW_CONTROLS{
      Control::VIEW_1,
      Control::VIEW_2,
      Control::VIEW_3,
      Control::VIEW_4,
  };

  // The controls that are held down.
  class ControlSet {
  public:
    ControlSet() = default;
    ControlSet(std::initializer_list<Control> held) {
      for (const Control control : held) {
        Add(control);
      }
    }

    void Add(Control control) {
      Set(control, true);
    }

    void Set(Control control, bool isHeld) {
      bits.set(static_cast<std::size_t>(control), isHeld);
    }

    void Add(const ControlSet& others) {
      bits |= others.bits;
    }

    [[nodiscard]] bool Has(Control control) const {
      return bits.test(static_cast<std::size_t>(control));
    }

    [[nodiscard]] std::uint32_t Bits() const {
      return static_cast<std::uint32_t>(bits.to_ulong());
    }

    bool operator==(const ControlSet&) const = default;

  private:
    std::bitset<static_cast<std::size_t>(Control::COUNT)> bits;
  };

  // The controls in this tick, next to those in the tick before.
  class Controls {
  public:
    // Starts the next tick.
    void Advance(const ControlSet& held) {
      before = now;
      now = held;
    }

    [[nodiscard]] bool IsHeld(Control control) const {
      return now.Has(control);
    }

    // Held now but not in the tick before.
    [[nodiscard]] bool IsPressed(Control control) const {
      return now.Has(control) && !before.Has(control);
    }

    void AddTo(Fingerprint& fingerprint) const {
      fingerprint.Add(now.Bits());
      fingerprint.Add(before.Bits());
    }

  private:
    ControlSet now;
    ControlSet before;
  };

}  // namespace ace::game
