#pragma once

#include "game/base/Controls.hpp"
#include "game/base/Fingerprint.hpp"
#include "game/player/SaveData.hpp"
#include "game/screens/Doors.hpp"
#include "game/screens/Props.hpp"
#include "math/space/Pose.hpp"
#include "math/space/Vector3.hpp"

#include <cstdint>
#include <optional>

namespace ace::game {

  // The sequence that follows a completed stage: cards with the credits and
  // the stage's rank come and go before a wheel of lines. Original: 0x40f590
  // and 0x40f820. It also picks at random whether a Japanese system sees the
  // credits in Japanese; ours are in English. And it shows the credits after
  // every stage; ours does once (Game::FinishRace), and else the rank alone.
  class ClosingScreen {
  public:
    enum class Card : std::uint8_t {
      // Whose work the game is, in three lines.
      MAKER,
      // The game's name.
      GAME,
      DIRECTOR,
      GRAPHICS,
      SOUND,
      MUSIC,
      RANK,
      PRODUCTION,
    };

    struct ShownCard {
      Card card = Card::MAKER;
      // Of its words, from 0 to 1.
      float brightness = 0.0f;
    };

    enum class Kind : std::uint8_t {
      // All the cards, as in the original.
      CREDITS,
      // The rank's card alone, which the button cuts short. Only ours.
      RANK,
    };

    explicit ClosingScreen(Rank rank = Rank::NONE, Kind kind = Kind::CREDITS);

    // Returns true in the tick it is over.
    bool Advance(const Controls& controls);

    [[nodiscard]] bool ShowsCredits() const;
    // Original: 0x454740, read by 0x40f820.
    [[nodiscard]] Rank StageRank() const;
    [[nodiscard]] std::optional<ShownCard> CardShown() const;
    // Whether the last tick started the lap sound, which goes with the rank.
    [[nodiscard]] bool SoundsRank() const;

    [[nodiscard]] const Props& Models() const;
    [[nodiscard]] const Doors& DoorsAhead() const;
    static math::Pose Camera();
    // The way the light shines, one unit long.
    static math::Vector3 Light();
    void AddTo(Fingerprint& fingerprint) const;

  private:
    Rank rank;
    Kind kind;
    // When it is over, on the screen's own clock. The button brings it
    // nearer.
    double end;
    int ticks = 0;
    Props props;
    Doors doors;
  };

}  // namespace ace::game
