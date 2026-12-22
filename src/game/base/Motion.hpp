#pragma once

#include "game/base/Fingerprint.hpp"
#include "math/space/Pose.hpp"

namespace ace::game {

  // Something that moves: where it is after the last tick and where it was
  // one tick before, so that pictures can be drawn in between. Every tick
  // calls one of the two, even when it stays where it is; otherwise the
  // pictures would go over its last step again and again.
  class Motion {
  public:
    Motion() = default;
    explicit Motion(const math::Pose& pose) : before(pose), now(pose) {}

    void MoveTo(const math::Pose& pose) {
      before = now;
      now = pose;
    }

    // Puts it somewhere else at once: no picture shows it on the way.
    void JumpTo(const math::Pose& pose) {
      before = pose;
      now = pose;
    }

    [[nodiscard]] const math::Pose& Now() const {
      return now;
    }

    // Where a picture shows it, part of the way (0 to 1) from the tick
    // before to the last one.
    [[nodiscard]] math::Pose At(float part) const {
      return math::Between(before, now, part);
    }

    void AddTo(Fingerprint& fingerprint) const {
      fingerprint.Add(before);
      fingerprint.Add(now);
    }

  private:
    math::Pose before;
    math::Pose now;
  };

}  // namespace ace::game
