#include "game/screens/ClosingScreen.hpp"

#include "game/base/Ticks.hpp"
#include "math/space/Orientation.hpp"

#include <algorithm>
#include <array>

namespace ace::game {

  namespace {

    // All on the screen's own clock. When it is over: with the credits, and
    // with the rank alone.
    constexpr double CREDITS_END = 2700.0;
    constexpr double RANK_END = 450.0;

    // The doors take this long to open at the start and to close at the end.
    constexpr double DOORS = 100.0;

    // When the rank's card comes, among the credits and alone.
    constexpr double RANK_AMONG_CREDITS = 2000.0;
    constexpr double RANK_ALONE = 50.0;
    // How long after that its sound starts.
    constexpr double RANK_SOUND = 100.0;

    // A card comes a while after its time has begun, and is gone as long
    // before it ends.
    constexpr double EDGE = 30.0;
    constexpr double FADE = 60.0;

    double RankFrom(ClosingScreen::Kind kind) {
      return kind == ClosingScreen::Kind::CREDITS ? RANK_AMONG_CREDITS
                                                  : RANK_ALONE;
    }

  }  // namespace

  ClosingScreen::ClosingScreen(Rank rank, Kind kind)
      : rank(rank),
        kind(kind),
        end(kind == Kind::CREDITS ? CREDITS_END : RANK_END) {}

  bool ClosingScreen::Advance(const Controls& controls) {
    constexpr double SPIN = -0.02;
    const double time = ScreenTimeAt(ticks);
    // Not before the card is fully there: who presses through the results
    // still sees it.
    if (kind == Kind::RANK && controls.IsPressed(Control::BUTTON) &&
        time > RANK_ALONE + EDGE + FADE) {
      end = std::min(end, time + DOORS);
    }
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
    if (ScreenTimeAt(ticks + 1) < DOORS) {
      doors.Open(time);
    } else if (time > end - DOORS) {
      doors.Close(time - (end - DOORS));
    }
    ++ticks;
    return time > end;
  }

  bool ClosingScreen::ShowsCredits() const {
    return kind == Kind::CREDITS;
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
        Span{.card = Card::RANK, .from = RANK_AMONG_CREDITS},
        Span{.card = Card::PRODUCTION, .from = 2400.0},
    };
    const double time = ScreenTimeAt(ticks);
    // The card, if it can be seen between these two times.
    const auto shownIn = [time](Card card, double from,
                                double to) -> std::optional<ShownCard> {
      const double brightness = std::clamp(
          (std::min(time - from, to - time) - EDGE) / FADE, 0.0, 1.0);
      if (brightness == 0.0) {
        return std::nullopt;
      }
      return ShownCard{
          .card = card,
          .brightness = static_cast<float>(brightness),
      };
    };
    if (kind == Kind::RANK) {
      return shownIn(Card::RANK, RANK_ALONE, end);
    }
    for (const Span& span : SPANS) {
      if (const auto shown =
              shownIn(span.card, span.from, span.from + LENGTH_OF_CARD)) {
        return shown;
      }
    }
    return std::nullopt;
  }

  bool ClosingScreen::SoundsRank() const {
    const double sound = RankFrom(kind) + RANK_SOUND;
    return ScreenTimeAt(ticks - 1) > sound && ScreenTimeAt(ticks - 2) <= sound;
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
    fingerprint.Add(static_cast<int>(kind));
    fingerprint.Add(end);
    fingerprint.Add(ticks);
    props.AddTo(fingerprint);
    doors.AddTo(fingerprint);
  }

}  // namespace ace::game
