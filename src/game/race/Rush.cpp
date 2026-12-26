#include "game/race/Rush.hpp"

#include <algorithm>

namespace ace::game {

  void Rush::Follow(float speed) {
    // The fastest machine goes 48 without a push; a boost pad brings them to
    // 65 to 90, a jump to 50 to 70.
    constexpr float FROM = 50.0f;
    constexpr float TO = 64.0f;
    constexpr float COMING = 0.5f;
    constexpr float GOING = 0.05f;
    constexpr float NOTHING = 0.002f;
    const float wanted = std::clamp((speed - FROM) / (TO - FROM), 0.0f, 1.0f);
    before = now;
    now += (wanted - now) * (wanted > now ? COMING : GOING);
    if (wanted <= 0.0f && now < NOTHING) {
      now = 0.0f;
    }
  }

  void Rush::Stay() {
    before = now;
  }

  float Rush::At(float part) const {
    return (1.0f - part) * before + part * now;
  }

}  // namespace ace::game
