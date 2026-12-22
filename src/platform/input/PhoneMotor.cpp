#include "platform/input/PhoneMotor.hpp"

#include "platform/system/Device.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

// Android's, through SDL. An iPhone's is in PhoneMotor.mm.
namespace ace::platform {

  struct PhoneMotor::Motor {
    struct Close {
      void operator()(SDL_Haptic* open) const {
        SDL_CloseHaptic(open);
      }
    };
    std::unique_ptr<SDL_Haptic, Close> haptic;
    bool isRunning = false;
  };

  namespace {

    // On Android SDL lists the phone's own motor here and no other.
    SDL_Haptic* OpenFirst() {
      int count = 0;
      const std::unique_ptr<SDL_HapticID, decltype(&SDL_free)> all(
          SDL_GetHaptics(&count), SDL_free);
      return count > 0 ? SDL_OpenHaptic(*all) : nullptr;
    }

  }  // namespace

  PhoneMotor::PhoneMotor() {
    // A computer's would be a steering wheel's or a joystick's.
    if (!IS_PHONE || !SDL_InitSubSystem(SDL_INIT_HAPTIC)) {
      return;
    }
    auto opened = std::make_unique<Motor>();
    opened->haptic.reset(OpenFirst());
    if (opened->haptic && SDL_InitHapticRumble(opened->haptic.get())) {
      motor = std::move(opened);
    }
  }

  // SDL_Quit ends the rest.
  PhoneMotor::~PhoneMotor() = default;

  void PhoneMotor::Vibrate(const std::optional<game::Motors>& felt) {
    if (!motor) {
      return;
    }
    // Three ticks, as a gamepad's.
    constexpr Uint32 LONGEST_MS = 100;
    const game::Motors motors = felt.value_or(game::Motors{});
    const float strength = std::max(motors.strong, motors.light);
    if (strength > 0.0f) {
      SDL_PlayHapticRumble(motor->haptic.get(), strength, LONGEST_MS);
    } else if (motor->isRunning) {
      SDL_StopHapticRumble(motor->haptic.get());
    }
    motor->isRunning = strength > 0.0f;
  }

}  // namespace ace::platform
