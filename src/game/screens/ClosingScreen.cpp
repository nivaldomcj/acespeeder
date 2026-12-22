#include "game/screens/ClosingScreen.hpp"

#include "game/base/Ticks.hpp"
#include "math/space/Orientation.hpp"

#include <algorithm>
#include <array>

namespace ace::game {

  bool ClosingScreen::Advance() {
    constexpr double SPIN = -0.02;
    constexpr double OPEN = 100.0;
    constexpr double CLOSING = 2600.0;
    const double time = ScreenTimeAt(ticks);
    props.Advance();
    props.Put({
        .kind = PropKind::ROLL,
        .pose =
            {
                .position = {.x = 1200.0f},
                .orientation = math::AroundY(static_cast<float>(time * SPIN)),
            },
    });
    doors.Advance();
    if (ScreenTimeAt(ticks + 1) < OPEN) {
      doors.Open(time);
    } else if (time > CLOSING) {
      doors.Close(time - CLOSING);
    }
    const bool isOver = ticks >= LENGTH;
    ++ticks;
    return isOver;
  }

  int ClosingScreen::TicksLeft() const {
    return std::max(LENGTH - ticks, 0);
  }

  Rank ClosingScreen::StageRank() const {
    return rank;
  }

  std::optional<ClosingScreen::ShownCard> ClosingScreen::CardShown() const {
    struct Span {
      Card card = Card::MAKER;
      double from = 0.0;
    };
    constexpr double LENGTH_OF_CARD = 300.0;
    // Original: 0x4494e0.
    constexpr std::array<Span, 8> SPANS{
        Span{.card = Card::MAKER, .from = 0.0},
        Span{.card = Card::GAME, .from = 300.0},
        Span{.card = Card::DIRECTOR, .from = 700.0},
        Span{.card = Card::GRAPHICS, .from = 1000.0},
        Span{.card = Card::SOUND, .from = 1300.0},
        Span{.card = Card::MUSIC, .from = 1600.0},
        Span{.card = Card::RANK, .from = 2000.0},
        Span{.card = Card::PRODUCTION, .from = 2400.0},
    };
    const double time = ScreenTimeAt(ticks);
    for (const Span& span : SPANS) {
      const double part = (time - span.from) / LENGTH_OF_CARD;
      if (part < 0.0 || part >= 1.0) {
        continue;
      }
      // It comes from a tenth of its time on, and is gone a tenth before
      // the end.
      constexpr double EDGE = 0.1;
      constexpr double FADE = 0.2;
      const double brightness =
          std::clamp((std::min(part, 1.0 - part) - EDGE) / FADE, 0.0, 1.0);
      if (brightness > 0.0) {
        return ShownCard{
            .card = span.card,
            .brightness = static_cast<float>(brightness),
        };
      }
    }
    return std::nullopt;
  }

  bool ClosingScreen::SoundsRank() const {
    // The tick after which its clock is past 2,100.
    constexpr int SOUND = 1273;
    return ticks == SOUND + 1;
  }

  const Props& ClosingScreen::Models() const {
    return props;
  }

  const Doors& ClosingScreen::DoorsAhead() const {
    return doors;
  }

  // Original: in 0x40f190.
  math::Pose ClosingScreen::Camera() {
    return {
        .position = {.y = 300.0f, .z = -1000.0f},
        .orientation = math::Facing({.y = 400.0f, .z = -1000.0f}, {}),
    };
  }

  math::Vector3 ClosingScreen::Light() {
    return math::Normalized({.x = -100.0f, .y = -200.0f, .z = -500.0f});
  }

  void ClosingScreen::AddTo(Fingerprint& fingerprint) const {
    fingerprint.Add(static_cast<int>(rank));
    fingerprint.Add(ticks);
    props.AddTo(fingerprint);
    doors.AddTo(fingerprint);
  }

}  // namespace ace::game
