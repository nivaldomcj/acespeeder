#include "game/camera/CameraMarks.hpp"

#include <cassert>

namespace ace::game {

  CameraMark AlongMarks(std::span<const CameraMark> marks, double time) {
    assert(!marks.empty() && time >= marks.front().time);
    CameraMark from = marks.front();
    for (const CameraMark& to : marks.subspan(1)) {
      if (time < to.time) {
        const auto part =
            static_cast<float>((time - from.time) / (to.time - from.time));
        return {
            .time = time,
            .place = Mix(from.place, to.place, part),
            .target = Mix(from.target, to.target, part),
        };
      }
      from = to;
    }
    return from;
  }

}  // namespace ace::game
