#pragma once

#include "game/base/Fingerprint.hpp"
#include "math/space/Pose.hpp"

#include <cstdint>
#include <vector>

namespace ace::game {

  // One of the models that the screens around the races are made of.
  enum class PropKind : std::uint8_t {
    // The menu's: the game's name, what is around it and under it, and the
    // board behind the settings.
    TITLE,
    BACKGROUND,
    DISC,
    SETTINGS_BOARD,
    // The menu's carousels, numbered from 0.
    MODE_BOX,
    MACHINE,
    STAGE_BOARD,
    COURSE_BOARD,
    // The opening's: the maker's initials, the ground they fly over, and
    // the word above them.
    LETTER_T,
    LETTER_N,
    OPENING_GROUND,
    PRODUCTION,
    // The course demo's: the sign with the game's name over the start line,
    // and the tunnel it flies through at the end.
    START_SIGN,
    TUNNEL,
    // What turns behind the closing sequence.
    ROLL,
  };

  // A model on a screen and where it stands.
  struct Prop {
    PropKind kind = PropKind::TITLE;
    // Which one of those that there are several of.
    int number = 0;
    math::Pose pose;
    // Whether it is somewhere else from one tick to the next, instead of
    // moving there.
    bool jumps = false;

    bool operator==(const Prop&) const = default;
  };

  // The models on a screen, after the last tick and the one before.
  class Props {
  public:
    // Starts the next tick, with nothing on the screen.
    void Advance();

    // Puts a model on the screen, or somewhere else if it is there already.
    void Put(const Prop& prop);

    // Takes one off the screen, if it is there.
    void Remove(PropKind kind, int number);

    // From here on nothing moves from where it was in the tick before.
    void Cut();

    // Those of the last tick.
    [[nodiscard]] const std::vector<Prop>& Now() const;

    // The same, part of the way (0 to 1) from where they were in the tick
    // before.
    [[nodiscard]] std::vector<Prop> At(float part) const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    std::vector<Prop> before;
    std::vector<Prop> now;
  };

}  // namespace ace::game
