#pragma once

#include "game/Controls.hpp"
#include "game/Fingerprint.hpp"
#include "game/RaceSetup.hpp"
#include "game/SaveData.hpp"

#include <cstdint>
#include <optional>

namespace ace::game {

  // The title and, behind it, what to play. For now one page stands in for
  // the menu's real ones: up and down change what to do, left and right the
  // course. Racing and Practice take only the stages that are open, Replay
  // only the courses with a replay. Original: 0x420510.
  class MenuScreen {
  public:
    enum class Choice : std::uint8_t { RACING, PRACTICE, REPLAY, EXIT };

    // Where the menu leads.
    enum class End : std::uint8_t { RACE, ATTRACT, EXIT };

    // setup is the last race's, where the choice starts.
    explicit MenuScreen(const RaceSetup& setup);

    // replays: the courses that have one; save: which stages are open.
    // Returns where the menu leads, in the tick it is over.
    std::optional<End> Advance(const Controls& controls,
                               const CourseSet& replays, const SaveData& save);

    // Whether the button would start what is chosen.
    [[nodiscard]] bool CanStart(const CourseSet& replays,
                                const SaveData& save) const;

    // What the player chose to race.
    [[nodiscard]] RaceSetup Setup() const;

    [[nodiscard]] bool IsTitle() const;
    [[nodiscard]] Choice Chosen() const;
    void AddTo(Fingerprint& fingerprint) const;

  private:
    void AdvanceTitle(const Controls& controls);
    void AdvanceChoice(const Controls& controls, const CourseSet& replays,
                       const SaveData& save);
    void Leave(End to);

    bool onTitle = true;
    Choice choice = Choice::RACING;
    int course = 0;
    int machine = 0;
    // Since the title or the choice appeared, or since the menu began to
    // close.
    int ticks = 0;
    std::optional<End> leaving;
  };

}  // namespace ace::game
