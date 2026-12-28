#pragma once

#include "game/base/Controls.hpp"
#include "game/base/Fingerprint.hpp"
#include "game/base/Random.hpp"
#include "game/course/Course.hpp"
#include "game/course/RaceSetup.hpp"
#include "game/player/SaveData.hpp"
#include "game/race/Replay.hpp"
#include "game/race/Sounds.hpp"
#include "game/screens/AttractMode.hpp"
#include "game/screens/ClosingScreen.hpp"
#include "game/screens/CourseDemoScreen.hpp"
#include "game/screens/MenuScreen.hpp"
#include "game/screens/OpeningScreen.hpp"
#include "game/screens/RaceScreen.hpp"

#include <cstdint>
#include <optional>
#include <variant>

namespace ace::game {

  // The player has left the game.
  struct ExitScreen {
    void AddTo(Fingerprint& /*fingerprint*/) const {}
  };

  using Screen = std::variant<OpeningScreen, MenuScreen, RaceScreen,
                              CourseDemoScreen, ClosingScreen, ExitScreen>;

  // The whole game: which screen it is on and all that the screens hand on
  // to each other. It knows nothing of windows, files or real time: whoever
  // runs it calls Advance once for each tick, with the controls held then,
  // and brings the replays and the courses it asks for. Original: 0x41cc20.
  class Game {
  public:
    // seed: for the random numbers; the same seed and controls give the
    // same game. replays: the courses that have one; save: what earlier
    // runs left; picked: the race picked last in an earlier run; stages: how
    // many there are, the original's or, with the remix, all; hasWindow:
    // whether the player can set one, as not on a phone. It starts with the
    // opening, or on the menu if the options in the save say so.
    explicit Game(std::uint64_t seed, const CourseSet& replays = {},
                  const SaveData& save = {}, const RaceSetup& picked = {},
                  int stages = STAGES, bool hasWindow = true);

    // Runs one tick. Nothing happens while the game needs a replay or a
    // course.
    void Advance(const ControlSet& held);

    // The course whose replay is to be played back next, while the game
    // doesn't have it yet. It is asked for before the course itself.
    [[nodiscard]] std::optional<CourseNumber> NeededReplay() const;

    // Brings that replay, whose machine becomes the player's. Without one
    // the game goes back to the menu and takes the course to have none.
    void GiveReplay(std::optional<Replay> needed);

    // The course the next screen takes place on, while the game doesn't
    // have it yet. The last screen stays until then.
    [[nodiscard]] std::optional<CourseNumber> NeededCourse() const;

    // Brings that course and starts the screen that needs it.
    void GiveCourse(Course needed);

    [[nodiscard]] const Screen& CurrentScreen() const;

    // Whether the player has chosen to leave the game: its doors still shut,
    // and then there is only the ExitScreen.
    [[nodiscard]] bool IsLeaving() const;

    // The course of the race or course demo that is on, or of the last one.
    [[nodiscard]] const Course& CurrentCourse() const;

    // The race or course demo that is on, or the last one. The menu forgets
    // it as it opens.
    [[nodiscard]] const RaceSetup& Setup() const;

    // The race the player picked last in the menu, or the one given at the
    // start: the menu opens on it, also in the next run.
    [[nodiscard]] const RaceSetup& Picked() const;

    [[nodiscard]] const SaveData& Saved() const;
    [[nodiscard]] const CourseSet& Replays() const;

    // How the window is now, for the settings page: ownSize as in Options.
    // Whoever runs the game keeps that itself, and makes the window another
    // one when the player changes these options.
    void NoteWindow(bool isFullscreen,
                    const std::optional<WindowSize>& ownSize);

    // How many times the game has changed what it saves: whoever runs it
    // writes the save and the settings when this goes up. The original
    // writes savedata.dat at each of these moments but one: when the player
    // picks a race, which only the menu's next opening needs. A view of the
    // camera picked in a race doesn't count: it is in the settings alone.
    [[nodiscard]] int SaveCount() const;

    // How many times the player has deleted the saved game: whoever runs the
    // game writes the new save and takes the player's replays away when this
    // goes up, and then says whether all could go and which replays are left.
    // SaveCount goes up with it.
    [[nodiscard]] int DeletionCount() const;
    void NoteDeletion(bool isAll, const CourseSet& replaysLeft);

    // The last race the player chose to keep, the course it was on, and how
    // many there were: whoever runs the game writes it when that goes up.
    [[nodiscard]] const Replay& KeptReplay() const;
    [[nodiscard]] CourseNumber KeptReplayCourse() const;
    [[nodiscard]] int KeptReplayCount() const;

    // The sound effects of the last tick. Silent when the player has turned
    // them off.
    [[nodiscard]] const TickSounds& Sounds() const;
    // The music to be heard now. None also when the player has turned it off.
    [[nodiscard]] std::optional<Tune> Music() const;

    // Stands for everything that decides how the game goes on, except the
    // course's own data.
    [[nodiscard]] std::uint64_t StateFingerprint() const;

  private:
    enum class Destination : std::uint8_t { RACE, COURSE_DEMO };

    // Each runs one tick of a screen and goes to the next one when it is
    // over. The screen passed in is gone then.
    void Run(OpeningScreen& opening);
    void Run(MenuScreen& menu);
    void Run(RaceScreen& race);
    void Run(CourseDemoScreen& demo);
    void Run(ClosingScreen& closing);
    void Run(ExitScreen& exit);
    // Opens the menu and forgets the last race.
    void OpenMenu();
    void ShowAttractMode();
    // The race is over, with the power and the time the player's car had.
    void FinishRace(float power, double time);
    void FailRace();
    void KeepReplay(const RaceScreen& race);
    // Racing and Practice keep the best times.
    void KeepRecords(const RaceScreen& race);
    // Goes to a screen that takes place on setup's course, as soon as the
    // game has that course and the replay, if it plays one.
    void GoTo(Destination next);
    void Start();
    void PlayTune(int number);

    int stages = STAGES;
    bool hasWindow = true;
    Screen screen;
    Controls controls;
    RaceSetup setup;
    RaceSetup picked;
    Random random;
    // Only for what shows and changes nothing else, such as the others'
    // machines in a race.
    Random looks;
    CourseSet replays;
    SaveData save;
    int saveCount = 0;
    int deletionCount = 0;
    Replay keptReplay;
    CourseNumber keptReplayCourse;
    int keptReplayCount = 0;
    AttractMode attractMode;
    // Where the game is going, and what it needs first.
    Destination destination = Destination::RACE;
    bool needsReplay = false;
    bool needsCourse = false;
    // To be played back by the race that starts next.
    Replay nextReplay;
    Course course;
    // Which one course is.
    std::optional<CourseNumber> courseNumber;
    // What the game sounds like decides nothing in it.
    TickSounds sounds;
    std::optional<Tune> tune;
    int tunesStarted = 0;
  };

}  // namespace ace::game
