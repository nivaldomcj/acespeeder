#pragma once

#include "game/race/Vibration.hpp"

#include <memory>
#include <optional>

namespace ace::platform {

  // The motor inside a phone, for a player who holds it. A phone or tablet
  // without one stays still, and so does a computer.
  class PhoneMotor {
  public:
    PhoneMotor();
    ~PhoneMotor();
    PhoneMotor(const PhoneMotor&) = delete;
    PhoneMotor& operator=(const PhoneMotor&) = delete;
    PhoneMotor(PhoneMotor&&) = delete;
    PhoneMotor& operator=(PhoneMotor&&) = delete;

    // Once a tick, how a gamepad's two motors would run: a phone has one,
    // so the stronger counts. None while nothing can be felt: it may sleep.
    void Vibrate(const std::optional<game::Motors>& felt);

  private:
    struct Motor;
    // None without a motor.
    std::unique_ptr<Motor> motor;
  };

}  // namespace ace::platform
