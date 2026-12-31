#pragma once

#include "game/base/Controls.hpp"
#include "game/base/Fingerprint.hpp"
#include "game/course/RaceSetup.hpp"
#include "game/player/SaveData.hpp"
#include "game/race/Sounds.hpp"
#include "game/screens/Doors.hpp"
#include "game/screens/Props.hpp"
#include "math/space/Pose.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace ace::game {

  // The title and, behind it, the pages on which the player picks what to
  // play. A page comes in while the one before still leaves. Racing goes by
  // the machine and the stage, Practice by the course too, Replay by the
  // stage and the course. Racing and Practice take only the machines and the
  // stages that are open, Replay only the courses with a replay. The remix's
  // stages, where they are there, stand in the same circle after the
  // original's. Original: 0x420510 and 0x422d30, whose menu starts anew each
  // time it opens; ours opens on the race the player picked last.
  class MenuScreen {
  public:
    // Original: 200 to 1200. Its page 1100, for the password of the edition
    // that was sold, is never opened, and is left out.
    enum class Page : std::uint8_t {
      // The doors open, before the title comes.
      INTRO,
      TITLE,
      MODES,
      MACHINES,
      STAGES,
      COURSES,
      SETTINGS,
      // The doors close: on to a race, to the attract mode or out of the
      // game.
      TO_RACE,
      TO_ATTRACT,
      TO_EXIT,
    };

    // The modes page's, in the order they stand in.
    enum class Choice : std::uint8_t {
      RACING,
      PRACTICE,
      REPLAY,
      SETTINGS,
      EXIT,
    };

    // What the settings' board shows: a short list, or the page behind one of
    // its rows. The original has a single page with three rows, for the sound,
    // the graphics and the resolution.
    enum class SettingsPage : std::uint8_t {
      LIST,
      GRAPHICS,
      SCREEN,
      SOUND_AND_CONTROLS,
    };

    enum class SettingRow : std::uint8_t {
      // The list's. They set nothing: the button leads to a page, or to the
      // question whether to delete the saved game.
      TO_GRAPHICS,
      TO_SCREEN,
      TO_SOUND_AND_CONTROLS,
      DELETE_SAVE,
      // The graphics': all of them at once, then each.
      QUALITY,
      TEXTURES,
      SKY_LIGHT,
      REFLECTIONS,
      SHADOWS,
      SPEED_EFFECTS,
      DAMAGE_SMOKE,
      // How smooth the edges are.
      SMOOTHING,
      GLOW,
      SKY,
      // The gates and the buildings.
      SCENERY,
      SEARCHLIGHTS,
      // The screen's. Fullscreen, or a window.
      DISPLAY,
      SCREEN_SIZE,
      START_MAXIMIZED,
      // Wide, or the original's 4:3.
      PICTURE,
      // How far behind the machine a race's camera is.
      CAMERA,
      // Whether a race shows its map.
      MAP,
      // Whether the game starts on the menu.
      SKIP_INTRO,
      // The sound's and the controls'.
      MUSIC,
      SOUND_EFFECTS,
      VIBRATION,
    };

    // How far the player is with deleting the saved game: the answer that is
    // chosen while it is asked, and then, until the page is left, that it is
    // done, or that some of its files could not go.
    enum class Deletion : std::uint8_t {
      NONE,
      ASKED_NO,
      ASKED_YES,
      DONE,
      PARTLY,
    };

    enum class Event : std::uint8_t {
      // The menu is over, and leads there.
      RACE,
      ATTRACT,
      EXIT,
      // A page of the settings was left: they are to be kept. The menu goes
      // on.
      SETTINGS_KEPT,
      // The player wants to start over: the progress is to go, and the
      // settings stay. The menu goes on.
      SAVE_DELETED,
    };

    // How many modes there are to choose from.
    static constexpr int CHOICES = 5;

    // With the mode of the race the player picked last in front, and once a
    // mode is chosen, its machine, stage and course; Racing starts on the
    // stage's first course. Nothing picked yet: Racing, the first machine
    // and course 1-1, as the original's menu always opens. stages: how many
    // there are; the picked one is one of them. hasWindow: whether the player
    // can set one, as not on a phone.
    explicit MenuScreen(const RaceSetup& picked = {}, int stages = STAGES,
                        bool hasWindow = true);

    [[nodiscard]] static Choice ChoiceOf(RaceMode mode);

    // Where a mode's pages start, its machine, stage and course: on the last
    // pick's, but Racing on the stage's first course, and Racing and
    // Practice on the first machine or stage if the pick's isn't open.
    [[nodiscard]] static RaceSetup PagesStart(Choice mode,
                                              const RaceSetup& picked,
                                              const SaveData& save);

    // replays: the courses that have one; save: which machines and stages are
    // open, and the options, which the settings page changes.
    std::optional<Event> Advance(const Controls& controls,
                                 const CourseSet& replays, SaveData& save);

    // Whether all of the saved game could go, once the player deleted it.
    void NoteDeletion(bool isAll);

    // The page the player is on; the others are leaving.
    [[nodiscard]] Page CurrentPage() const;
    // How long it has been there, in ticks.
    [[nodiscard]] int PageTicks() const;

    // Whether the button would go on from what is chosen on this page.
    [[nodiscard]] bool CanGoOn(const CourseSet& replays,
                               const SaveData& save) const;

    // Whether a model of the carousels stands for a machine or a stage that
    // isn't open, which the button doesn't take.
    [[nodiscard]] bool IsClosed(PropKind kind, int number,
                                const SaveData& save) const;

    [[nodiscard]] Choice Chosen() const;
    // What is chosen on the machines' page and the next two.
    [[nodiscard]] RaceSetup Setup() const;
    [[nodiscard]] SettingsPage CurrentSettings() const;
    // The rows of that page, from the top: some are there only for a window.
    [[nodiscard]] std::vector<SettingRow> Rows(const Options& options) const;
    [[nodiscard]] SettingRow ChosenRow() const;
    [[nodiscard]] Deletion CurrentDeletion() const;
    // Whether the question before it is open.
    [[nodiscard]] bool IsAskingToDelete() const;
    // The sound the last tick started.
    [[nodiscard]] std::optional<Sound> SoundStarted() const;

    [[nodiscard]] const Props& Models() const;
    [[nodiscard]] const Doors& DoorsAhead() const;
    static math::Pose Camera();
    void AddTo(Fingerprint& fingerprint) const;

  private:
    enum class Step : std::uint8_t {
      OPEN,
      // Leaving, after the button: what was chosen flies at the player.
      CONFIRMED,
      // Leaving, after back.
      LEFT,
    };

    struct ShownPage {
      Page page = Page::INTRO;
      Step step = Step::OPEN;
      // Since the step began.
      int ticks = 0;
      // How many models its carousel has. A page of courses keeps its own
      // while it leaves, whatever stage the player turns to by then.
      int count = 0;
    };

    // Whether a page that was leaving has left.
    static bool IsGone(const ShownPage& shown);
    void Open(Page page);
    // The player is done with a page, and the next one comes in.
    void Leave(ShownPage& shown, Step step, Page next);
    // The keys do nothing for so long.
    void Lock(double time);
    [[nodiscard]] bool IsLocked() const;

    // Puts the page's models where they are in this tick.
    void Place(const ShownPage& shown);
    void PlaceCarousel(const ShownPage& shown);
    void PlaceTitle(const ShownPage& shown);
    void PlaceSettingsBoard(const ShownPage& shown);

    // One tick of an open page.
    std::optional<Event> Run(ShownPage& shown, const Controls& controls,
                             const CourseSet& replays, SaveData& save);
    void RunTitle(ShownPage& shown, const Controls& controls);
    void RunCarousel(ShownPage& shown, const Controls& controls,
                     const CourseSet& replays, const SaveData& save);
    std::optional<Event> RunSettings(ShownPage& shown, const Controls& controls,
                                     Options& options);
    // The button on a row of the list.
    void OpenRow(const Options& options);
    void ChangeSetting(int step, Options& options);
    static void ChangeQuality(int step, Options& options);
    // The question whether to delete the saved game.
    std::optional<Event> RunQuestion(const Controls& controls);

    // How many there are to choose from on a page with a carousel.
    [[nodiscard]] int CountOn(Page page) const;
    [[nodiscard]] int ChosenOn(Page page) const;
    void Choose(Page page, int number);
    // Where the button and back lead from a page with a carousel; nowhere if
    // what is chosen can't be played.
    [[nodiscard]] std::optional<Page> PageAfter(Page page,
                                                const CourseSet& replays,
                                                const SaveData& save) const;
    [[nodiscard]] Page PageBefore(Page page) const;

    // Two can be leaving when the third comes. Pages are gone through in
    // this order, and a new one takes the first free place, as in the
    // original: that decides whether it starts in this tick or the next.
    std::array<std::optional<ShownPage>, 3> pages{ShownPage{}};
    // What is chosen on each page with a carousel: the mode, the machine, the
    // stage and the course.
    std::array<int, 4> choices{};
    // The race picked last, on which the pages start.
    RaceSetup picked;
    int stages = STAGES;
    bool hasWindow = true;
    SettingsPage settings = SettingsPage::LIST;
    SettingRow row = SettingRow::TO_GRAPHICS;
    Deletion deletion = Deletion::NONE;
    // Which way the open page's carousel turns: 1, -1 or 0.
    int turn = 0;
    int turnTicks = 0;
    // The keys do nothing until so long on the screen's clock after the last
    // one that counted.
    double lock = 0.0;
    int lockTicks = 0;
    // Since the menu opened.
    int ticks = 0;
    std::optional<Sound> sound;
    Props props;
    Doors doors;
  };

}  // namespace ace::game
