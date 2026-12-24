#include "game/screens/MenuScreen.hpp"

#include "game/base/Ticks.hpp"
#include "game/screens/Easing.hpp"
#include "math/numbers/Trigonometry.hpp"
#include "math/space/Orientation.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>

namespace ace::game {

  namespace {

    using Page = MenuScreen::Page;

    // How long the keys do nothing after a page was left, and how long the
    // page takes to leave, on the screen's clock.
    constexpr double PAGE_LOCK = 70.0;
    // The same for the question before the saved game is deleted, about as
    // long as a carousel turns: quick taps don't run through it.
    constexpr double QUESTION_LOCK = 16.0;
    constexpr double LEAVING_TIME = 80.0;
    constexpr double INTRO_TIME = 30.0;
    // The doors take so long to open or close.
    constexpr double DOORS_TIME = 100.0;

    // Turning this far about its axis each step of the clock.
    constexpr double SPIN = -0.03;

    // Models that stand in a circle; the chosen one is in front.
    struct Carousel {
      PropKind kind = PropKind::MODE_BOX;
      // How long it takes to turn by one.
      double turnTime = 0.0;
    };

    constexpr Carousel CarouselOf(Page page) {
      switch (page) {
        case Page::MACHINES:
          return {.kind = PropKind::MACHINE, .turnTime = 16.0};
        case Page::STAGES:
          return {.kind = PropKind::STAGE_BOARD, .turnTime = 15.0};
        case Page::COURSES:
          return {.kind = PropKind::COURSE_BOARD, .turnTime = 15.0};
        default:
          return {.kind = PropKind::MODE_BOX, .turnTime = 18.0};
      }
    }

    // The angle from one model to the next. All but a whole circle in the
    // end, by the original's own numbers for five, six and eight.
    constexpr double SpacingOf(int count) {
      constexpr double CIRCLE = 6.28;
      switch (count) {
        case 5:
          return 1.256;
        case 6:
          return 1.0466666;
        case 8:
          return 0.785;
        default:
          return CIRCLE / count;
      }
    }

    constexpr bool HasCarousel(Page page) {
      return page == Page::MODES || page == Page::MACHINES ||
             page == Page::STAGES || page == Page::COURSES;
    }

    // Where a page's choice is kept.
    constexpr std::size_t IndexOf(Page page) {
      return static_cast<std::size_t>(page) -
             static_cast<std::size_t>(Page::MODES);
    }

    // Where each of the modes leads.
    constexpr Page PageOf(MenuScreen::Choice choice) {
      using Choice = MenuScreen::Choice;
      switch (choice) {
        case Choice::RACING:
        case Choice::PRACTICE:
          return Page::MACHINES;
        case Choice::REPLAY:
          return Page::STAGES;
        case Choice::SETTINGS:
          return Page::SETTINGS;
        case Choice::EXIT:
          return Page::TO_EXIT;
      }
    }

    // One step forward or back among so many, around in a circle.
    constexpr int Around(int value, int step, int count) {
      return (value + step + count) % count;
    }

    math::Orientation Spinning(double time, double pace = SPIN) {
      return math::AroundY(static_cast<float>(time * pace));
    }

    // How high something is that falls out of sight, after a small hop.
    double FallingAway(double time) {
      constexpr double PACE = 0.005;
      constexpr double HEIGHT = 400.0;
      return (Bounce(time * PACE) - 1.0) * HEIGHT;
    }

    // How high something is that comes down into its place.
    double ComingDown(double time) {
      constexpr double PACE = 0.03;
      constexpr double HEIGHT = 200.0;
      return SwingIn(time * PACE) * HEIGHT;
    }

  }  // namespace

  std::optional<MenuScreen::Event> MenuScreen::Advance(const Controls& controls,
                                                       const CourseSet& replays,
                                                       SaveData& save) {
    sound.reset();
    props.Advance();
    doors.Advance();
    const double time = ScreenTimeAt(ticks);
    props.Put({
        .kind = PropKind::BACKGROUND,
        .pose =
            {
                .position = math::VectorOf(0.0, -250.0, 0.0),
                .orientation = Spinning(time, -0.0075),
            },
    });
    props.Put({
        .kind = PropKind::DISC,
        .pose =
            {
                .position = math::VectorOf(0.0, -40.0, 0.0),
                .orientation = Spinning(time, 0.0225),
            },
    });
    std::optional<Event> event;
    for (std::optional<ShownPage>& shown : pages) {
      if (shown && IsGone(*shown)) {
        shown.reset();
      }
      if (!shown) {
        continue;
      }
      if (shown->step == Step::OPEN && HasCarousel(shown->page) &&
          ScreenTimeAt(turnTicks) > CarouselOf(shown->page).turnTime) {
        Choose(shown->page, Around(ChosenOn(shown->page), turn, shown->count));
        turn = 0;
      }
      Place(*shown);
      if (shown->step == Step::OPEN) {
        const std::optional<Event> told = Run(*shown, controls, replays, save);
        if (told) {
          event = told;
        }
      }
      ++shown->ticks;
    }
    ++ticks;
    ++turnTicks;
    ++lockTicks;
    return event;
  }

  bool MenuScreen::IsGone(const ShownPage& shown) {
    return shown.step != Step::OPEN &&
           ScreenTimeAt(shown.ticks) >
               (shown.page == Page::INTRO ? DOORS_TIME : LEAVING_TIME);
  }

  void MenuScreen::Open(Page page) {
    for (std::optional<ShownPage>& place : pages) {
      if (!place) {
        place = {
            .page = page,
            .count = HasCarousel(page) ? CountOn(page) : 0,
        };
        return;
      }
    }
  }

  void MenuScreen::Leave(ShownPage& shown, Step step, Page next) {
    Open(next);
    shown.step = step;
    shown.ticks = 0;
    lock = PAGE_LOCK;
    lockTicks = 0;
  }

  bool MenuScreen::IsLocked() const {
    return ScreenTimeAt(lockTicks) <= lock;
  }

  void MenuScreen::Place(const ShownPage& shown) {
    const double time = ScreenTimeAt(shown.ticks);
    switch (shown.page) {
      case Page::INTRO:
        doors.Open(time);
        break;
      case Page::TITLE:
        PlaceTitle(shown);
        break;
      case Page::MODES:
      case Page::MACHINES:
      case Page::STAGES:
      case Page::COURSES:
        PlaceCarousel(shown);
        break;
      case Page::SETTINGS:
        PlaceSettingsBoard(shown);
        break;
      case Page::TO_RACE:
      case Page::TO_ATTRACT:
      case Page::TO_EXIT:
        doors.Close(time);
        break;
    }
  }

  void MenuScreen::PlaceTitle(const ShownPage& shown) {
    constexpr double AHEAD = -50.0;
    const double time = ScreenTimeAt(shown.ticks);
    math::Vector3 place;
    if (shown.step == Step::OPEN) {
      constexpr double PACE = 0.014;
      constexpr double HEIGHT = 200.0;
      place = math::VectorOf(0.0, Bounce(time * PACE) * HEIGHT, AHEAD);
    } else {
      constexpr double SPEED = 7.0;
      place = math::VectorOf(0.0, FallingAway(time), AHEAD - time * SPEED);
    }
    props.Put({
        .kind = PropKind::TITLE,
        .pose =
            {
                .position = place,
                .orientation = Spinning(ScreenTimeAt(ticks)),
            },
    });
  }

  void MenuScreen::PlaceCarousel(const ShownPage& shown) {
    constexpr double FRONT = 3.14;
    constexpr double RADIUS = 100.0;
    // Each comes so much later than the one before.
    constexpr double APART = 3.0;
    const Carousel carousel = CarouselOf(shown.page);
    const int chosen = ChosenOn(shown.page);
    const double time = ScreenTimeAt(shown.ticks);
    const bool isOpen = shown.step == Step::OPEN;
    const double turned =
        isOpen ? turn * ScreenTimeAt(turnTicks) / carousel.turnTime : 0.0;
    for (int number = 0; number < shown.count; ++number) {
      const double angle =
          (number - chosen - turned) * SpacingOf(shown.count) + FRONT;
      math::Vector3 place;
      if (isOpen) {
        const double since = time - number * APART;
        if (since <= 0.0) {
          // Not even if it is still leaving from the last time.
          props.Remove(carousel.kind, number);
          continue;
        }
        place = math::VectorOf(math::Sin(angle) * RADIUS, ComingDown(since),
                               math::Cos(angle) * RADIUS);
      } else if (shown.step == Step::CONFIRMED && number == chosen) {
        constexpr double RISE = 1.3;
        constexpr double SPEED = 2.0;
        place = math::VectorOf(0.0, time * RISE, -(RADIUS + time * SPEED));
      } else {
        place = math::VectorOf(math::Sin(angle) * (RADIUS + time),
                               FallingAway(time),
                               math::Cos(angle) * (RADIUS + time));
      }
      props.Put({
          .kind = carousel.kind,
          .number = number,
          .pose =
              {
                  .position = place,
                  .orientation = Spinning(ScreenTimeAt(ticks)),
              },
      });
    }
  }

  void MenuScreen::PlaceSettingsBoard(const ShownPage& shown) {
    constexpr double HEIGHT = 20.0;
    constexpr double AHEAD = -120.0;
    constexpr double SWAY_PACE = 0.05;
    constexpr double SWAY = 0.1;
    constexpr float TILT = 0.3f;
    const double time = ScreenTimeAt(shown.ticks);
    const double sway = math::Sin(ScreenTimeAt(ticks) * SWAY_PACE) * SWAY;
    const math::Orientation away =
        math::AroundY(static_cast<float>(sway)) * math::AroundX(TILT);
    props.Put({
        .kind = PropKind::SETTINGS_BOARD,
        .pose =
            {
                .position =
                    shown.step == Step::OPEN
                        ? math::VectorOf(0.0, HEIGHT + ComingDown(time), AHEAD)
                        : math::VectorOf(0.0, HEIGHT + FallingAway(time),
                                         AHEAD - time),
                // It faces the player.
                .orientation =
                    {
                        .right = -1.0f * away.right,
                        .up = away.up,
                        .forward = -1.0f * away.forward,
                    },
            },
    });
  }

  std::optional<MenuScreen::Event> MenuScreen::Run(ShownPage& shown,
                                                   const Controls& controls,
                                                   const CourseSet& replays,
                                                   SaveData& save) {
    const bool isShut = ScreenTimeAt(shown.ticks) > DOORS_TIME;
    switch (shown.page) {
      case Page::INTRO:
        if (ScreenTimeAt(shown.ticks) > INTRO_TIME) {
          // Its doors go on opening.
          Open(Page::TITLE);
          shown.step = Step::CONFIRMED;
        }
        break;
      case Page::TITLE:
        RunTitle(shown, controls);
        break;
      case Page::MODES:
      case Page::MACHINES:
      case Page::STAGES:
      case Page::COURSES:
        RunCarousel(shown, controls, replays, save);
        break;
      case Page::SETTINGS:
        return RunSettings(shown, controls, save.options);
      case Page::TO_RACE:
        return isShut ? std::optional(Event::RACE) : std::nullopt;
      case Page::TO_ATTRACT:
        return isShut ? std::optional(Event::ATTRACT) : std::nullopt;
      case Page::TO_EXIT:
        return isShut ? std::optional(Event::EXIT) : std::nullopt;
    }
    return std::nullopt;
  }

  void MenuScreen::RunTitle(ShownPage& shown, const Controls& controls) {
    constexpr double FIRST_PRESS = 50.0;
    constexpr double PATIENCE = 500.0;
    const double time = ScreenTimeAt(shown.ticks);
    if (time > FIRST_PRESS && controls.IsPressed(Control::BUTTON)) {
      sound = Sound::CONFIRM;
      Leave(shown, Step::CONFIRMED, Page::MODES);
    } else if (time > PATIENCE) {
      Leave(shown, Step::CONFIRMED, Page::TO_ATTRACT);
    }
  }

  void MenuScreen::RunCarousel(ShownPage& shown, const Controls& controls,
                               const CourseSet& replays, const SaveData& save) {
    if (IsLocked()) {
      return;
    }
    const bool isRight = controls.IsHeld(Control::RIGHT);
    if (isRight || controls.IsHeld(Control::LEFT)) {
      sound = Sound::CURSOR;
      turn = isRight ? 1 : -1;
      turnTicks = 0;
      lock = CarouselOf(shown.page).turnTime;
      lockTicks = 0;
      return;
    }
    if (controls.IsPressed(Control::BUTTON)) {
      sound = Sound::CONFIRM;
      const std::optional<Page> next = PageAfter(shown.page, replays, save);
      if (!next) {
        return;
      }
      const bool isMode = shown.page == Page::MODES;
      if (*next == Page::COURSES &&
          ChosenOn(Page::COURSES) >= CountOn(Page::COURSES)) {
        // From a stage with more courses.
        Choose(Page::COURSES, 0);
      }
      Leave(shown, Step::CONFIRMED, *next);
      if (isMode) {
        const RaceSetup start = PagesStart(Chosen(), picked, save);
        Choose(Page::MACHINES, start.machine);
        Choose(Page::STAGES, start.course.stage);
        Choose(Page::COURSES, start.course.course);
      }
    } else if (controls.IsPressed(Control::BACK)) {
      sound = Sound::BACK;
      Leave(shown, Step::LEFT, PageBefore(shown.page));
    }
  }

  std::optional<MenuScreen::Event> MenuScreen::RunSettings(
      ShownPage& shown, const Controls& controls, Options& options) {
    if (row == SettingRow::START_MAXIMIZED && options.fullscreen) {
      // Its row has just gone.
      row = SettingRow::DISPLAY;
    }
    if (IsLocked()) {
      return std::nullopt;
    }
    if (IsAskingToDelete()) {
      return RunQuestion(controls);
    }
    const auto moveRow = [&](int step) {
      const std::vector<SettingRow> rows = Rows(options);
      const auto place = std::ranges::find(rows, row) - rows.begin();
      row = rows.at(static_cast<std::size_t>(Around(
          static_cast<int>(place), step, static_cast<int>(rows.size()))));
    };
    const bool isSetting = row != SettingRow::DELETE_SAVE;
    if (!isSetting && controls.IsPressed(Control::BUTTON)) {
      sound = Sound::CONFIRM;
      deletion = Deletion::ASKED_NO;
      lock = QUESTION_LOCK;
      lockTicks = 0;
    } else if (!isSetting && (controls.IsPressed(Control::RIGHT) ||
                              controls.IsPressed(Control::LEFT))) {
      return std::nullopt;
    } else if (controls.IsPressed(Control::RIGHT)) {
      sound = Sound::CURSOR;
      ChangeSetting(1, options);
    } else if (controls.IsPressed(Control::LEFT) ||
               controls.IsPressed(Control::BUTTON)) {
      // The original's button leaves the page, as going back does.
      sound = Sound::CURSOR;
      ChangeSetting(-1, options);
    } else if (controls.IsPressed(Control::UP)) {
      sound = Sound::CURSOR;
      moveRow(-1);
    } else if (controls.IsPressed(Control::DOWN)) {
      sound = Sound::CURSOR;
      moveRow(1);
    } else if (controls.IsPressed(Control::BACK)) {
      sound = Sound::CONFIRM;
      row = SettingRow::SOUND;
      deletion = Deletion::NONE;
      Leave(shown, Step::LEFT, Page::MODES);
      return Event::SETTINGS_KEPT;
    }
    return std::nullopt;
  }

  std::optional<MenuScreen::Event> MenuScreen::RunQuestion(
      const Controls& controls) {
    if (controls.IsPressed(Control::BACK)) {
      sound = Sound::BACK;
      deletion = Deletion::NONE;
    } else if (controls.IsPressed(Control::LEFT) !=
               controls.IsPressed(Control::RIGHT)) {
      // Each answer has its side: a finger that rests after a swipe counts
      // again, and must not turn a no into a yes.
      const Deletion answer = controls.IsPressed(Control::LEFT)
                                  ? Deletion::ASKED_YES
                                  : Deletion::ASKED_NO;
      if (answer != deletion) {
        sound = Sound::CURSOR;
        deletion = answer;
        lock = QUESTION_LOCK;
        lockTicks = 0;
      }
    } else if (controls.IsPressed(Control::BUTTON)) {
      if (deletion == Deletion::ASKED_YES) {
        sound = Sound::CONFIRM;
        deletion = Deletion::DONE;
        // The race picked last may not be open any more.
        picked = {};
        return Event::SAVE_DELETED;
      }
      sound = Sound::BACK;
      deletion = Deletion::NONE;
    }
    return std::nullopt;
  }

  void MenuScreen::ChangeSetting(int step, Options& options) {
    constexpr int SOUNDS = 4;
    switch (row) {
      case SettingRow::SOUND: {
        // To the right both, only music, only effects, neither.
        const int sounds =
            Around((options.music ? 2 : 0) + (options.soundEffects ? 1 : 0),
                   -step, SOUNDS);
        options.music = sounds >= 2;
        options.soundEffects = sounds % 2 == 1;
        break;
      }
      case SettingRow::GRAPHICS: {
        // Each of the original's with the glow and then without it.
        const int graphics =
            Around(2 * options.graphics + (options.glow ? 0 : 1), step,
                   2 * Options::GRAPHICS_LEVELS);
        options.graphics = graphics / 2;
        options.glow = graphics % 2 == 0;
        break;
      }
      case SettingRow::SCREEN_SIZE:
        if (options.fullscreen || options.ownSize) {
          // Back to a window of the size picked last.
          options.fullscreen = false;
          options.ownSize.reset();
        } else {
          options.chosenScreenSize =
              Around(options.chosenScreenSize, step, Options::SCREEN_SIZES);
        }
        break;
      case SettingRow::DISPLAY:
        options.fullscreen = !options.fullscreen;
        break;
      case SettingRow::START_MAXIMIZED:
        options.startsMaximized = !options.startsMaximized;
        break;
      case SettingRow::PICTURE:
        options.widePicture = !options.widePicture;
        break;
      case SettingRow::SMOOTHING:
        options.smoothing =
            Around(options.smoothing, step, Options::SMOOTHINGS);
        break;
      case SettingRow::LOOK:
        options.newLook = !options.newLook;
        break;
      case SettingRow::MAP:
        options.showsMap = !options.showsMap;
        break;
      case SettingRow::VIBRATION:
        options.vibration = !options.vibration;
        break;
      case SettingRow::DELETE_SAVE:
        break;
    }
  }

  MenuScreen::MenuScreen(const RaceSetup& picked, int stages, bool hasWindow)
      : choices{
            static_cast<int>(ChoiceOf(picked.mode)),
            picked.machine,
            picked.course.stage,
            picked.course.course,
        },
        picked(picked),
        stages(stages),
        hasWindow(hasWindow) {
    assert(picked.machine >= 0 && picked.machine < MACHINES);
    assert(picked.course.stage >= 0 && picked.course.stage < stages);
    assert(picked.course.course >= 0 &&
           picked.course.course < CoursesIn(picked.course.stage));
  }

  RaceSetup MenuScreen::PagesStart(Choice mode, const RaceSetup& picked,
                                   const SaveData& save) {
    RaceSetup start = picked;
    // Racing has no page for the course, and runs a stage from its first.
    if (mode == Choice::RACING) {
      start.course.course = 0;
    }
    // Racing and Practice can't start on a machine or a stage that isn't
    // open, as when the save was deleted and the settings were not.
    if (mode != Choice::REPLAY) {
      if (!save.HasMachine(start.machine)) {
        start.machine = 0;
      }
      if (!save.IsOpen(start.course.stage)) {
        start.course.stage = 0;
      }
    }
    return start;
  }

  MenuScreen::Choice MenuScreen::ChoiceOf(RaceMode mode) {
    switch (mode) {
      case RaceMode::RACING:
        return Choice::RACING;
      case RaceMode::PRACTICE:
        return Choice::PRACTICE;
      case RaceMode::REPLAY:
        return Choice::REPLAY;
    }
    return Choice::RACING;
  }

  int MenuScreen::CountOn(Page page) const {
    switch (page) {
      case Page::MACHINES:
        return MACHINES;
      case Page::STAGES:
        return stages;
      case Page::COURSES:
        return CoursesIn(ChosenOn(Page::STAGES));
      default:
        return CHOICES;
    }
  }

  int MenuScreen::ChosenOn(Page page) const {
    return choices.at(IndexOf(page));
  }

  void MenuScreen::Choose(Page page, int number) {
    choices.at(IndexOf(page)) = number;
  }

  std::optional<MenuScreen::Page> MenuScreen::PageAfter(
      Page page, const CourseSet& replays, const SaveData& save) const {
    const Choice choice = Chosen();
    const CourseNumber course = Setup().course;
    switch (page) {
      case Page::MODES:
        return PageOf(choice);
      case Page::MACHINES:
        if (IsClosed(PropKind::MACHINE, ChosenOn(Page::MACHINES), save)) {
          return std::nullopt;
        }
        return Page::STAGES;
      case Page::STAGES:
        if (IsClosed(PropKind::STAGE_BOARD, course.stage, save)) {
          return std::nullopt;
        }
        return choice == Choice::RACING ? Page::TO_RACE : Page::COURSES;
      case Page::COURSES:
        if (choice == Choice::REPLAY &&
            !replays.test(static_cast<std::size_t>(course.Index()))) {
          return std::nullopt;
        }
        return Page::TO_RACE;
      default:
        return std::nullopt;
    }
  }

  MenuScreen::Page MenuScreen::PageBefore(Page page) const {
    switch (page) {
      case Page::MACHINES:
        return Page::MODES;
      case Page::STAGES:
        return Chosen() == Choice::REPLAY ? Page::MODES : Page::MACHINES;
      case Page::COURSES:
        return Page::STAGES;
      default:
        return Page::TITLE;
    }
  }

  MenuScreen::Page MenuScreen::CurrentPage() const {
    for (const std::optional<ShownPage>& shown : pages) {
      if (shown && shown->step == Step::OPEN) {
        return shown->page;
      }
    }
    return Page::INTRO;
  }

  int MenuScreen::PageTicks() const {
    for (const std::optional<ShownPage>& shown : pages) {
      if (shown && shown->step == Step::OPEN) {
        return shown->ticks;
      }
    }
    return 0;
  }

  bool MenuScreen::CanGoOn(const CourseSet& replays,
                           const SaveData& save) const {
    const Page page = CurrentPage();
    return !HasCarousel(page) || PageAfter(page, replays, save).has_value();
  }

  bool MenuScreen::IsClosed(PropKind kind, int number,
                            const SaveData& save) const {
    // Replay takes any machine and stage.
    if (Chosen() == Choice::REPLAY) {
      return false;
    }
    return (kind == PropKind::MACHINE && !save.HasMachine(number)) ||
           (kind == PropKind::STAGE_BOARD && !save.IsOpen(number));
  }

  MenuScreen::Choice MenuScreen::Chosen() const {
    return static_cast<Choice>(ChosenOn(Page::MODES));
  }

  RaceSetup MenuScreen::Setup() const {
    RaceSetup setup{
        .course =
            {
                .stage = ChosenOn(Page::STAGES),
                .course = ChosenOn(Page::COURSES),
            },
        .machine = ChosenOn(Page::MACHINES),
    };
    if (Chosen() == Choice::PRACTICE) {
      setup.mode = RaceMode::PRACTICE;
    } else if (Chosen() == Choice::REPLAY) {
      setup.mode = RaceMode::REPLAY;
    }
    return setup;
  }

  std::vector<MenuScreen::SettingRow> MenuScreen::Rows(
      const Options& options) const {
    std::vector<SettingRow> rows{SettingRow::SOUND, SettingRow::GRAPHICS};
    if (hasWindow) {
      rows.push_back(SettingRow::SCREEN_SIZE);
      rows.push_back(SettingRow::DISPLAY);
      if (!options.fullscreen) {
        rows.push_back(SettingRow::START_MAXIMIZED);
      }
    }
    rows.push_back(SettingRow::PICTURE);
    rows.push_back(SettingRow::SMOOTHING);
    rows.push_back(SettingRow::LOOK);
    rows.push_back(SettingRow::MAP);
    rows.push_back(SettingRow::VIBRATION);
    rows.push_back(SettingRow::DELETE_SAVE);
    return rows;
  }

  MenuScreen::SettingRow MenuScreen::ChosenRow() const {
    return row;
  }

  MenuScreen::Deletion MenuScreen::CurrentDeletion() const {
    return deletion;
  }

  bool MenuScreen::IsAskingToDelete() const {
    return deletion == Deletion::ASKED_NO || deletion == Deletion::ASKED_YES;
  }

  void MenuScreen::NoteDeletion(bool isAll) {
    if (deletion == Deletion::DONE && !isAll) {
      deletion = Deletion::PARTLY;
    }
  }

  std::optional<Sound> MenuScreen::SoundStarted() const {
    return sound;
  }

  const Props& MenuScreen::Models() const {
    return props;
  }

  const Doors& MenuScreen::DoorsAhead() const {
    return doors;
  }

  // It looks down on the disc. Original: in 0x422d30.
  math::Pose MenuScreen::Camera() {
    constexpr float DOWN = 0.3f;
    return {
        .position = {.y = 45.0f, .z = -200.0f},
        .orientation = math::AroundX(DOWN),
    };
  }

  void MenuScreen::AddTo(Fingerprint& fingerprint) const {
    for (const std::optional<ShownPage>& shown : pages) {
      fingerprint.Add(shown.has_value());
      const ShownPage page = shown.value_or(ShownPage{});
      fingerprint.Add(static_cast<int>(page.page));
      fingerprint.Add(static_cast<int>(page.step));
      fingerprint.Add(page.ticks);
      fingerprint.Add(page.count);
    }
    for (const int choice : choices) {
      fingerprint.Add(choice);
    }
    picked.AddTo(fingerprint);
    for (const int value : {
             static_cast<int>(row),
             static_cast<int>(deletion),
             turn,
             turnTicks,
             lockTicks,
             ticks,
         }) {
      fingerprint.Add(value);
    }
    fingerprint.Add(lock);
    props.AddTo(fingerprint);
    doors.AddTo(fingerprint);
  }

}  // namespace ace::game
