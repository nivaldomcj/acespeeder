#include "platform/input/PhoneMotor.hpp"

#import <CoreHaptics/CoreHaptics.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

// An iPhone's. SDL knows only a gamepad's motors there.
namespace ace::platform {

  namespace {

    // Of the engine that runs the motor.
    enum class State : std::uint8_t {
      ASLEEP,
      WAKING,
      AWAKE,
      // Until the next race.
      FAILED,
    };

    // The system calls back on threads of its own, also when the game has
    // let go of the engine.
    using SharedState = std::shared_ptr<std::atomic<State>>;

    // It hums on as strongly as it can; the player's intensity turns it
    // down.
    CHHapticPattern* Hum() {
      constexpr NSTimeInterval LONGEST = 30.0;
      CHHapticEventParameter* const intensity = [[CHHapticEventParameter alloc]
          initWithParameterID:CHHapticEventParameterIDHapticIntensity
                        value:1.0f];
      CHHapticEventParameter* const sharpness = [[CHHapticEventParameter alloc]
          initWithParameterID:CHHapticEventParameterIDHapticSharpness
                        value:0.3f];
      CHHapticEvent* const hum = [[CHHapticEvent alloc]
          initWithEventType:CHHapticEventTypeHapticContinuous
                 parameters:@[ intensity, sharpness ]
               relativeTime:0.0
                   duration:LONGEST];
      return [[CHHapticPattern alloc] initWithEvents:@[ hum ]
                                          parameters:@[]
                                               error:nil];
    }

  }  // namespace

  struct PhoneMotor::Motor {
    CHHapticEngine* engine = nil;
    // None until the first knock after the engine has woken.
    id<CHHapticPatternPlayer> player = nil;
    bool isRunning = false;
    // Another one each time it wakes, so that what the system still says of
    // the last time changes nothing.
    SharedState state = std::make_shared<std::atomic<State>>(State::ASLEEP);

    void Wake() {
      // Those from before it slept play no more.
      player = nil;
      isRunning = false;
      const auto now = std::make_shared<std::atomic<State>>(State::WAKING);
      state = now;
      // After a call, the background or a fault of the system's: woken again
      // with the next tick that is felt.
      engine.stoppedHandler = ^(CHHapticEngineStoppedReason /*reason*/) {
        *now = State::ASLEEP;
      };
      engine.resetHandler = ^{
        *now = State::ASLEEP;
      };
      [engine startWithCompletionHandler:^(NSError* error) {
        State expected = State::WAKING;
        now->compare_exchange_strong(
            expected, error == nil ? State::AWAKE : State::FAILED);
      }];
    }

    void Sleep() {
      if (*state != State::ASLEEP) {
        [engine stopWithCompletionHandler:nil];
      }
      *state = State::ASLEEP;
    }

    void Run(float strength) {
      if (player == nil) {
        player = [engine createPlayerWithPattern:Hum() error:nil];
      }
      CHHapticDynamicParameter* const intensity = [[CHHapticDynamicParameter
          alloc]
          initWithParameterID:CHHapticDynamicParameterIDHapticIntensityControl
                        value:strength
                 relativeTime:0.0];
      const bool isPlayed =
          player != nil &&
          (isRunning || [player startAtTime:CHHapticTimeImmediate
                                      error:nil] == YES) &&
          [player sendParameters:@[ intensity ]
                          atTime:CHHapticTimeImmediate
                           error:nil] == YES;
      isRunning = isPlayed;
      if (!isPlayed) {
        // It may hum all the same, as strongly as it can.
        [player stopAtTime:CHHapticTimeImmediate error:nil];
        // Unless the system has just put the engine to sleep: then the next
        // tick wakes it.
        State expected = State::AWAKE;
        state->compare_exchange_strong(expected, State::FAILED);
      }
    }

    void Rest() {
      if (isRunning) {
        [player stopAtTime:CHHapticTimeImmediate error:nil];
        isRunning = false;
      }
    }
  };

  PhoneMotor::PhoneMotor() {
    if (!CHHapticEngine.capabilitiesForHardware.supportsHaptics) {
      return;
    }
    auto made = std::make_unique<Motor>();
    made->engine = [[CHHapticEngine alloc] initAndReturnError:nil];
    if (made->engine == nil) {
      return;
    }
    // It leaves the game's sound alone.
    made->engine.playsHapticsOnly = YES;
    motor = std::move(made);
  }

  PhoneMotor::~PhoneMotor() {
    if (motor) {
      motor->Sleep();
    }
  }

  void PhoneMotor::Vibrate(const std::optional<game::Motors>& felt) {
    if (!motor) {
      return;
    }
    if (!felt) {
      motor->Sleep();
      return;
    }
    const State state = *motor->state;
    if (state == State::ASLEEP) {
      // Before anything is felt, as it takes a moment.
      motor->Wake();
    }
    if (state != State::AWAKE) {
      return;
    }
    const float strength = std::max(felt->strong, felt->light);
    if (strength > 0.0f) {
      motor->Run(strength);
    } else {
      motor->Rest();
    }
  }

}  // namespace ace::platform
