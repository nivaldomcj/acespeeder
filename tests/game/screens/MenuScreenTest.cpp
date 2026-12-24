#include "game/course/RaceSetup.hpp"
#include "game/screens/MenuScreen.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

using ace::game::Control;
using ace::game::Controls;
using ace::game::ControlSet;
using ace::game::CourseNumber;
using ace::game::CourseSet;
using ace::game::MenuScreen;
using ace::game::Options;
using ace::game::Prop;
using ace::game::PropKind;
using ace::game::RaceMode;
using ace::game::RaceSetup;
using ace::game::Rank;
using ace::game::SaveData;
using ace::game::STAGES;
using Choice = ace::game::MenuScreen::Choice;
using Deletion = ace::game::MenuScreen::Deletion;
using Event = ace::game::MenuScreen::Event;
using Page = ace::game::MenuScreen::Page;
using ace::game::Sound;
using Row = ace::game::MenuScreen::SettingRow;

namespace {

  // From the first tick until the title takes the button.
  constexpr int TITLE = 55;

  class OpenMenu {
  public:
    explicit OpenMenu(const CourseSet& replays = {}, const SaveData& save = {},
                      const RaceSetup& picked = {}, int stages = STAGES)
        : menu(picked, stages), replays(replays), save(save) {}

    std::optional<Event> Tick(const ControlSet& held = {}) {
      controls.Advance(held);
      return menu.Advance(controls, replays, save);
    }

    void Wait(int ticks) {
      for (int i = 0; i < ticks; ++i) {
        REQUIRE(!Tick().has_value());
      }
    }

    // Presses a key, lets it go, and waits until the menu listens again.
    std::optional<Event> Press(Control control) {
      constexpr int LISTENS_AGAIN = 50;
      std::optional<Event> event = Tick({control});
      for (int i = 0; i < LISTENS_AGAIN && !event; ++i) {
        event = Tick();
      }
      return event;
    }

    // From the title to the page behind this mode.
    void OpenMode(Choice choice) {
      Wait(TITLE);
      Press(Control::BUTTON);
      for (int i = 0; i < MenuScreen::CHOICES && menu.Chosen() != choice; ++i) {
        Press(Control::RIGHT);
      }
      REQUIRE(menu.Chosen() == choice);
      Press(Control::BUTTON);
    }

    // Waits for the doors to close.
    std::optional<Event> Ending() {
      constexpr int LONGEST = 100;
      std::optional<Event> event;
      for (int i = 0; i < LONGEST && !event; ++i) {
        event = Tick();
      }
      return event;
    }

    // As whoever runs the game does after a deletion.
    void Note(bool isAll) {
      menu.NoteDeletion(isAll);
    }

    [[nodiscard]] const MenuScreen& Menu() const {
      return menu;
    }
    [[nodiscard]] Page CurrentPage() const {
      return menu.CurrentPage();
    }
    [[nodiscard]] const Options& Settings() const {
      return save.options;
    }
    // As whoever runs the game does when the window is another.
    [[nodiscard]] Options& Change() {
      return save.options;
    }
    [[nodiscard]] bool CanGoOn() const {
      return menu.CanGoOn(replays, save);
    }

  private:
    MenuScreen menu;
    CourseSet replays;
    SaveData save;
    Controls controls;
  };

  // A menu for a player who has the remix, and a rank on every stage.
  OpenMenu WithRemix(const RaceSetup& picked = {}) {
    SaveData save;
    save.bestRanks.fill(Rank::F);
    return OpenMenu({}, save, picked, ace::game::ALL_STAGES);
  }

  // The models of a kind, in the order of their numbers.
  std::vector<Prop> Models(const MenuScreen& menu, PropKind kind) {
    std::vector<Prop> found;
    std::ranges::copy_if(
        menu.Models().Now(), std::back_inserter(found),
        [kind](const Prop& prop) { return prop.kind == kind; });
    std::ranges::sort(found, {}, &Prop::number);
    return found;
  }

}  // namespace

TEST_CASE("the title takes a fresh press once 31 ticks have gone by") {
  OpenMenu early;
  early.Wait(19 + 30);
  early.Press(Control::BUTTON);
  CHECK(early.CurrentPage() == Page::TITLE);

  OpenMenu held;
  for (int i = 0; i < 100; ++i) {
    held.Tick({Control::BUTTON});
  }
  CHECK(held.CurrentPage() == Page::TITLE);

  OpenMenu late;
  late.Wait(19 + 31);
  late.Press(Control::BUTTON);
  CHECK(late.CurrentPage() == Page::MODES);
}

TEST_CASE("Racing goes by the machine and the stage") {
  OpenMenu open;
  open.OpenMode(Choice::RACING);
  CHECK(open.CurrentPage() == Page::MACHINES);
  open.Press(Control::LEFT);
  CHECK(open.Menu().Setup().machine == 7);
  open.Press(Control::RIGHT);
  open.Press(Control::RIGHT);
  open.Press(Control::RIGHT);
  open.Press(Control::BUTTON);
  CHECK(open.CurrentPage() == Page::STAGES);
  open.Press(Control::BUTTON);
  CHECK(open.CurrentPage() == Page::TO_RACE);
  CHECK(open.Ending() == Event::RACE);
  CHECK(open.Menu().Setup() == RaceSetup{.machine = 2});
}

TEST_CASE("Practice goes by the machine, the stage and the course") {
  OpenMenu open;
  open.OpenMode(Choice::PRACTICE);
  open.Press(Control::BUTTON);
  open.Press(Control::BUTTON);
  CHECK(open.CurrentPage() == Page::COURSES);
  open.Press(Control::RIGHT);
  open.Press(Control::RIGHT);
  open.Press(Control::BUTTON);
  CHECK(open.Ending() == Event::RACE);
  CHECK(open.Menu().Setup() ==
        RaceSetup{.mode = RaceMode::PRACTICE, .course = {.course = 2}});
}

TEST_CASE("Replay goes by the stage and a course with a replay") {
  // 2-1 has none and 2-2 has one. No stage needs to be open.
  CourseSet replays;
  replays.set(7);
  OpenMenu open(replays);
  open.OpenMode(Choice::REPLAY);
  CHECK(open.CurrentPage() == Page::STAGES);
  open.Press(Control::RIGHT);
  open.Press(Control::BUTTON);
  CHECK(open.CurrentPage() == Page::COURSES);
  CHECK(!open.CanGoOn());
  open.Press(Control::BUTTON);
  CHECK(open.CurrentPage() == Page::COURSES);
  open.Press(Control::RIGHT);
  CHECK(open.CanGoOn());
  open.Press(Control::BUTTON);
  CHECK(open.Ending() == Event::RACE);
  CHECK(open.Menu().Setup() == RaceSetup{.mode = RaceMode::REPLAY,
                                         .course = {.stage = 1, .course = 1}});
}

TEST_CASE("the menu opens on the race the player picked last") {
  const RaceSetup picked{
      .mode = RaceMode::PRACTICE,
      .course = {.stage = 1, .course = 4},
      .machine = 3,
  };
  SaveData save;
  save.bestRanks.at(0) = Rank::C;
  OpenMenu open({}, save, picked);
  open.Wait(TITLE);
  open.Press(Control::BUTTON);
  CHECK(open.Menu().Chosen() == Choice::PRACTICE);
  open.Press(Control::BUTTON);
  CHECK(open.Menu().Setup().machine == 3);
  open.Press(Control::BUTTON);
  CHECK(open.Menu().Setup().course.stage == 1);
  open.Press(Control::BUTTON);
  CHECK(open.Menu().Setup().course.course == 4);
  open.Press(Control::BUTTON);
  CHECK(open.Ending() == Event::RACE);
  CHECK(open.Menu().Setup() == picked);
}

TEST_CASE("another mode starts on the last pick's machine, stage and course") {
  const RaceSetup picked{
      .mode = RaceMode::RACING,
      .course = {.stage = 2, .course = 5},
      .machine = 6,
  };
  CourseSet replays;
  replays.set(CourseNumber{.stage = 2, .course = 5}.Index());
  SaveData save;
  save.bestRanks.fill(Rank::F);
  OpenMenu open(replays, save, picked);
  open.OpenMode(Choice::PRACTICE);
  CHECK(open.Menu().Setup().machine == 6);
  open.Press(Control::RIGHT);
  REQUIRE(open.Menu().Setup().machine == 7);
  // Picking a mode again starts the rest on the last pick again.
  open.Press(Control::BACK);
  open.Press(Control::LEFT);
  REQUIRE(open.Menu().Chosen() == Choice::RACING);
  open.Press(Control::RIGHT);
  open.Press(Control::RIGHT);
  REQUIRE(open.Menu().Chosen() == Choice::REPLAY);
  open.Press(Control::BUTTON);
  CHECK(open.CurrentPage() == Page::STAGES);
  open.Press(Control::BUTTON);
  open.Press(Control::BUTTON);
  CHECK(open.Ending() == Event::RACE);
  CHECK(open.Menu().Setup() == RaceSetup{.mode = RaceMode::REPLAY,
                                         .course = picked.course,
                                         .machine = 6});
}

TEST_CASE("a picked stage that is no longer open gives the first") {
  // As when the save was deleted, but not the settings.
  const RaceSetup picked{
      .mode = RaceMode::PRACTICE,
      .course = {.stage = 2, .course = 4},
  };
  const Choice mode = GENERATE(Choice::RACING, Choice::PRACTICE);
  OpenMenu open({}, {}, picked);
  open.OpenMode(mode);
  open.Press(Control::BUTTON);
  CHECK(open.Menu().Setup().course.stage == 0);
  CHECK(open.CanGoOn());
  // Replay needs no open stage.
  CourseSet replays;
  replays.set(picked.course.Index());
  OpenMenu replay(replays, {}, picked);
  replay.OpenMode(Choice::REPLAY);
  CHECK(replay.Menu().Setup().course == picked.course);
}

TEST_CASE("Racing starts on a stage's first course after any pick") {
  OpenMenu open({}, {},
                RaceSetup{.mode = RaceMode::PRACTICE, .course = {.course = 4}});
  open.OpenMode(Choice::RACING);
  open.Press(Control::BUTTON);
  open.Press(Control::BUTTON);
  CHECK(open.Ending() == Event::RACE);
  CHECK(open.Menu().Setup() == RaceSetup{});
}

TEST_CASE("a menu that opens on a pick shows its mode in front") {
  OpenMenu open({}, {}, RaceSetup{.mode = RaceMode::REPLAY});
  open.Wait(TITLE);
  open.Press(Control::BUTTON);
  open.Wait(60);
  const std::vector<Prop> boxes = Models(open.Menu(), PropKind::MODE_BOX);
  REQUIRE(boxes.size() == 5);
  CHECK(std::ranges::min_element(boxes, {}, [](const Prop& prop) {
          return prop.pose.position.z;
        })->number == static_cast<int>(Choice::REPLAY));
}

TEST_CASE("Racing and Practice take a stage once the one before has a rank") {
  const Choice mode = GENERATE(Choice::RACING, Choice::PRACTICE);
  SaveData save;
  save.bestRanks.at(0) = Rank::F;
  OpenMenu open({}, save);
  open.OpenMode(mode);
  open.Press(Control::BUTTON);
  open.Press(Control::RIGHT);
  open.Press(Control::RIGHT);
  REQUIRE(open.Menu().Setup().course.stage == 2);
  CHECK(!open.CanGoOn());
  open.Press(Control::BUTTON);
  CHECK(open.CurrentPage() == Page::STAGES);
  open.Press(Control::LEFT);
  CHECK(open.CanGoOn());
  open.Press(Control::BUTTON);
  CHECK(open.CurrentPage() != Page::STAGES);
}

TEST_CASE("Racing and Practice take a machine once its stage has a rank") {
  const Choice mode = GENERATE(Choice::RACING, Choice::PRACTICE);
  SaveData save;
  save.bestRanks.at(0) = Rank::F;
  OpenMenu open({}, save);
  open.OpenMode(mode);
  for (int i = 0; i < 5; ++i) {
    CHECK(open.CanGoOn());
    open.Press(Control::RIGHT);
  }
  REQUIRE(open.Menu().Setup().machine == 5);
  CHECK(!open.CanGoOn());
  open.Press(Control::BUTTON);
  CHECK(open.CurrentPage() == Page::MACHINES);
  open.Press(Control::LEFT);
  open.Press(Control::BUTTON);
  CHECK(open.CurrentPage() == Page::STAGES);
  CHECK(open.Menu().Setup().machine == 4);
}

TEST_CASE("the menu knows which of its models stand for what isn't open") {
  SaveData save;
  save.bestRanks.at(0) = Rank::F;
  const auto closed = [&save](Choice mode, PropKind kind, int count) {
    OpenMenu open({}, save);
    open.OpenMode(mode);
    std::vector<int> numbers;
    for (int number = 0; number < count; ++number) {
      if (open.Menu().IsClosed(kind, number, save)) {
        numbers.push_back(number);
      }
    }
    return numbers;
  };
  for (const Choice mode : {Choice::RACING, Choice::PRACTICE}) {
    CHECK(closed(mode, PropKind::MACHINE, 8) == std::vector{5, 6, 7});
    CHECK(closed(mode, PropKind::STAGE_BOARD, STAGES) ==
          std::vector{2, 3, 4, 5});
  }
  // Replay takes every stage.
  CHECK(closed(Choice::REPLAY, PropKind::STAGE_BOARD, STAGES).empty());
  // Nothing else is ever closed.
  CHECK(
      closed(Choice::RACING, PropKind::MODE_BOX, MenuScreen::CHOICES).empty());
  CHECK(closed(Choice::RACING, PropKind::COURSE_BOARD, 6).empty());
}

TEST_CASE("a picked machine that isn't open gives the first") {
  // As when the save was deleted, but not the settings.
  const RaceSetup picked{.mode = RaceMode::PRACTICE, .machine = 6};
  const Choice mode = GENERATE(Choice::RACING, Choice::PRACTICE);
  OpenMenu open({}, {}, picked);
  open.OpenMode(mode);
  CHECK(open.Menu().Setup().machine == 0);
  CHECK(open.CanGoOn());
  // Replay has no page for the machine, and takes any.
  OpenMenu replay(CourseSet{}.set(), {}, picked);
  replay.OpenMode(Choice::REPLAY);
  replay.Press(Control::BUTTON);
  replay.Press(Control::BUTTON);
  CHECK(replay.Ending() == Event::RACE);
  // It stays the last pick.
  CHECK(replay.Menu().Setup().machine == picked.machine);
}

TEST_CASE("the remix's stages stand after the original's, evenly") {
  OpenMenu open = WithRemix();
  open.OpenMode(Choice::RACING);
  open.Press(Control::BUTTON);
  open.Wait(60);
  const std::vector<Prop> boards = Models(open.Menu(), PropKind::STAGE_BOARD);
  REQUIRE(boards.size() == 9);
  // As far from each to the next as from the last to the first.
  const auto apart = [&boards](std::size_t from, std::size_t to) {
    return Length(boards.at(to).pose.position - boards.at(from).pose.position);
  };
  for (std::size_t i = 0; i < boards.size(); ++i) {
    CHECK_THAT(apart(i, (i + 1) % boards.size()),
               Catch::Matchers::WithinAbs(68.4, 0.5));
  }
  // To the left of the first is the last.
  open.Press(Control::LEFT);
  CHECK(open.Menu().Setup().course.stage == 8);
  open.Press(Control::LEFT);
  open.Press(Control::LEFT);
  open.Press(Control::BUTTON);
  CHECK(open.Ending() == Event::RACE);
  CHECK(open.Menu().Setup() == RaceSetup{.course = {.stage = 6}});
}

TEST_CASE("without the remix there are the original's six stages") {
  OpenMenu open;
  open.OpenMode(Choice::RACING);
  open.Press(Control::BUTTON);
  open.Wait(60);
  CHECK(Models(open.Menu(), PropKind::STAGE_BOARD).size() == 6);
  open.Press(Control::LEFT);
  CHECK(open.Menu().Setup().course.stage == 5);
}

TEST_CASE("the remix's first stage takes a rank on the original's last") {
  SaveData save;
  for (int stage = 0; stage < STAGES - 1; ++stage) {
    save.Keep(stage, Rank::A);
  }
  OpenMenu open({}, save, {}, ace::game::ALL_STAGES);
  open.OpenMode(Choice::PRACTICE);
  open.Press(Control::BUTTON);
  for (int i = 0; i < 6; ++i) {
    open.Press(Control::RIGHT);
  }
  REQUIRE(open.Menu().Setup().course.stage == 6);
  CHECK(!open.CanGoOn());
}

TEST_CASE("a stage of the remix has four courses") {
  OpenMenu open = WithRemix(
      {.mode = RaceMode::PRACTICE, .course = {.stage = 5, .course = 5}});
  open.OpenMode(Choice::PRACTICE);
  open.Press(Control::BUTTON);
  open.Press(Control::RIGHT);
  open.Press(Control::BUTTON);
  REQUIRE(open.CurrentPage() == Page::COURSES);
  // The last pick's sixth course isn't there.
  CHECK(open.Menu().Setup().course == CourseNumber{.stage = 6});
  open.Wait(60);
  CHECK(Models(open.Menu(), PropKind::COURSE_BOARD).size() == 4);
  open.Press(Control::LEFT);
  CHECK(open.Menu().Setup().course.course == 3);
  open.Press(Control::RIGHT);
  CHECK(open.Menu().Setup().course.course == 0);
}

TEST_CASE("the courses that leave stay as many as they were") {
  OpenMenu open = WithRemix(
      {.mode = RaceMode::PRACTICE, .course = {.stage = 5, .course = 5}});
  open.OpenMode(Choice::PRACTICE);
  open.Press(Control::BUTTON);
  open.Press(Control::BUTTON);
  REQUIRE(open.CurrentPage() == Page::COURSES);
  open.Wait(60);
  // Back, and on to the next stage as soon as the menu listens.
  open.Tick({Control::BACK});
  std::optional<std::size_t> last;
  while (!Models(open.Menu(), PropKind::COURSE_BOARD).empty()) {
    last = Models(open.Menu(), PropKind::COURSE_BOARD).size();
    CHECK(last == 6);
    open.Tick({Control::RIGHT});
  }
  CHECK(last == 6);
  // The menu opens on a pick there, too.
  OpenMenu again = WithRemix(
      {.mode = RaceMode::PRACTICE, .course = {.stage = 7, .course = 3}});
  again.OpenMode(Choice::PRACTICE);
  again.Press(Control::BUTTON);
  again.Press(Control::BUTTON);
  CHECK(again.Menu().Setup().course == CourseNumber{.stage = 7, .course = 3});
}

TEST_CASE("back leads through the pages to the title") {
  OpenMenu open;
  open.OpenMode(Choice::PRACTICE);
  open.Press(Control::RIGHT);
  open.Press(Control::BUTTON);
  open.Press(Control::BUTTON);
  REQUIRE(open.CurrentPage() == Page::COURSES);
  for (const Page page : {Page::STAGES, Page::MACHINES, Page::MODES}) {
    open.Press(Control::BACK);
    CHECK(open.CurrentPage() == page);
  }
  CHECK(open.Menu().Setup().machine == 1);
  CHECK(open.Menu().Chosen() == Choice::PRACTICE);
  // Picking the mode again starts the rest anew.
  open.Press(Control::BUTTON);
  CHECK(open.Menu().Setup().machine == 0);
  open.Press(Control::BACK);
  open.Press(Control::BACK);
  CHECK(open.CurrentPage() == Page::TITLE);
  // There is nothing before the title.
  open.Wait(TITLE);
  open.Press(Control::BACK);
  CHECK(open.CurrentPage() == Page::TITLE);
}

TEST_CASE("a key that is held turns the carousel about three times a second") {
  OpenMenu open;
  open.Wait(TITLE);
  open.Press(Control::BUTTON);
  std::vector<int> turns;
  Choice last = open.Menu().Chosen();
  int sounds = 0;
  for (int tick = 0; tick < 60; ++tick) {
    open.Tick({Control::RIGHT});
    sounds += open.Menu().SoundStarted() == Sound::CURSOR ? 1 : 0;
    if (open.Menu().Chosen() != last) {
      turns.push_back(tick);
      last = open.Menu().Chosen();
    }
  }
  CHECK(turns == std::vector{11, 22, 33, 44, 55});
  CHECK(sounds == 6);
  // Once around.
  CHECK(last == Choice::RACING);
}

TEST_CASE("the menu says which sound a key makes") {
  OpenMenu open;
  open.Wait(TITLE);
  open.Tick({Control::BUTTON});
  CHECK(open.Menu().SoundStarted() == Sound::CONFIRM);
  open.Tick();
  CHECK(!open.Menu().SoundStarted().has_value());
  // It doesn't listen while the page comes in.
  open.Tick({Control::RIGHT});
  CHECK(!open.Menu().SoundStarted().has_value());
  open.Wait(45);
  open.Tick({Control::BACK});
  CHECK(open.Menu().SoundStarted() == Sound::BACK);
}

TEST_CASE("the settings are changed, and kept when the page is left") {
  OpenMenu open;
  open.OpenMode(Choice::SETTINGS);
  REQUIRE(open.CurrentPage() == Page::SETTINGS);
  const auto sounds = [&open] {
    return std::pair(open.Settings().music, open.Settings().soundEffects);
  };
  // Both, only music, only effects, neither, and around.
  CHECK(sounds() == std::pair(true, true));
  open.Press(Control::RIGHT);
  CHECK(sounds() == std::pair(true, false));
  open.Press(Control::RIGHT);
  CHECK(sounds() == std::pair(false, true));
  open.Press(Control::RIGHT);
  CHECK(sounds() == std::pair(false, false));
  open.Press(Control::RIGHT);
  CHECK(sounds() == std::pair(true, true));
  open.Press(Control::LEFT);
  CHECK(sounds() == std::pair(false, false));

  // Each of the original's eight with our glow and then without it.
  const auto graphics = [&open] {
    return std::pair(open.Settings().graphics, open.Settings().glow);
  };
  open.Press(Control::DOWN);
  CHECK(graphics() == std::pair(0, true));
  open.Press(Control::RIGHT);
  CHECK(graphics() == std::pair(0, false));
  open.Press(Control::RIGHT);
  CHECK(graphics() == std::pair(1, true));
  open.Press(Control::LEFT);
  open.Press(Control::LEFT);
  CHECK(graphics() == std::pair(0, true));
  // Nothing at all comes before everything.
  open.Press(Control::LEFT);
  CHECK(graphics() == std::pair(7, false));
  open.Press(Control::RIGHT);
  CHECK(graphics() == std::pair(0, true));

  open.Press(Control::DOWN);
  open.Press(Control::RIGHT);
  open.Press(Control::RIGHT);
  CHECK(open.Settings().chosenScreenSize == 0);

  CHECK(open.Press(Control::BACK) == Event::SETTINGS_KEPT);
  CHECK(open.CurrentPage() == Page::MODES);
  CHECK(open.Menu().ChosenRow() == Row::SOUND);
}

TEST_CASE("in the settings the button changes a row as Left does") {
  OpenMenu open;
  OpenMenu other;
  for (OpenMenu* const menu : {&open, &other}) {
    menu->OpenMode(Choice::SETTINGS);
  }
  // All but the last, which sets nothing.
  while (open.Menu().ChosenRow() != Row::DELETE_SAVE) {
    CAPTURE(static_cast<int>(open.Menu().ChosenRow()));
    const Options before = open.Settings();
    open.Tick({Control::BUTTON});
    CHECK(open.Menu().SoundStarted() == Sound::CURSOR);
    open.Tick();
    other.Press(Control::LEFT);
    CHECK(open.Settings() != before);
    CHECK(open.Settings() == other.Settings());
    // The page stays.
    CHECK(open.CurrentPage() == Page::SETTINGS);
    open.Press(Control::DOWN);
    other.Press(Control::DOWN);
    REQUIRE(open.Menu().ChosenRow() == other.Menu().ChosenRow());
  }
  CHECK(open.Press(Control::BACK) == Event::SETTINGS_KEPT);
}

TEST_CASE("our own rows come after the original's, and go around") {
  OpenMenu open;
  open.OpenMode(Choice::SETTINGS);
  open.Press(Control::UP);
  CHECK(open.Menu().ChosenRow() == Row::DELETE_SAVE);
  open.Press(Control::DOWN);
  CHECK(open.Menu().ChosenRow() == Row::SOUND);
  open.Press(Control::DOWN);
  open.Press(Control::DOWN);
  REQUIRE(open.Menu().ChosenRow() == Row::SCREEN_SIZE);

  // Each is on or off, whichever way it is changed.
  const auto check = [&open](Row row, bool Options::* setting, bool first) {
    open.Press(Control::DOWN);
    REQUIRE(open.Menu().ChosenRow() == row);
    CHECK(open.Settings().*setting == first);
    open.Press(Control::RIGHT);
    CHECK(open.Settings().*setting == !first);
    open.Press(Control::RIGHT);
    CHECK(open.Settings().*setting == first);
    open.Press(Control::LEFT);
    CHECK(open.Settings().*setting == !first);
    open.Press(Control::LEFT);
    CHECK(open.Settings().*setting == first);
  };
  check(Row::DISPLAY, &Options::fullscreen, false);
  check(Row::START_MAXIMIZED, &Options::startsMaximized, false);
  check(Row::PICTURE, &Options::widePicture, true);
  // Off, 2x and 4x, around in both ways, from 2x.
  open.Press(Control::DOWN);
  REQUIRE(open.Menu().ChosenRow() == Row::SMOOTHING);
  CHECK(open.Settings().smoothing == 1);
  for (const int right : {2, 0, 1}) {
    open.Press(Control::RIGHT);
    CHECK(open.Settings().smoothing == right);
  }
  for (const int left : {0, 2, 1}) {
    open.Press(Control::LEFT);
    CHECK(open.Settings().smoothing == left);
  }
  check(Row::LOOK, &Options::newLook, true);
  check(Row::MAP, &Options::showsMap, true);
  check(Row::VIBRATION, &Options::vibration, true);
}

TEST_CASE("only a window has a row on how it starts") {
  SaveData save;
  save.options.fullscreen = true;
  OpenMenu open({}, save);
  open.OpenMode(Choice::SETTINGS);
  CHECK(open.Menu().Rows(save.options) ==
        std::vector{Row::SOUND, Row::GRAPHICS, Row::SCREEN_SIZE, Row::DISPLAY,
                    Row::PICTURE, Row::SMOOTHING, Row::LOOK, Row::MAP,
                    Row::VIBRATION, Row::DELETE_SAVE});
  for (int i = 0; i < 4; ++i) {
    open.Press(Control::DOWN);
  }
  CHECK(open.Menu().ChosenRow() == Row::PICTURE);
  open.Press(Control::UP);
  // Back in a window, it is there again.
  open.Press(Control::RIGHT);
  CHECK(!open.Settings().fullscreen);
  open.Press(Control::DOWN);
  CHECK(open.Menu().ChosenRow() == Row::START_MAXIMIZED);
}

TEST_CASE("the row chosen can go when the window turns fullscreen") {
  OpenMenu open;
  open.OpenMode(Choice::SETTINGS);
  for (int i = 0; i < 4; ++i) {
    open.Press(Control::DOWN);
  }
  REQUIRE(open.Menu().ChosenRow() == Row::START_MAXIMIZED);
  open.Change().fullscreen = true;
  open.Tick();
  CHECK(open.Menu().ChosenRow() == Row::DISPLAY);
}

TEST_CASE("a phone has no window to set") {
  const Options options;
  CHECK(MenuScreen({}, ace::game::STAGES, false).Rows(options) ==
        std::vector{Row::SOUND, Row::GRAPHICS, Row::PICTURE, Row::SMOOTHING,
                    Row::LOOK, Row::MAP, Row::VIBRATION, Row::DELETE_SAVE});
}

TEST_CASE("from any other size the window goes back to the one picked last") {
  const Control key = GENERATE(Control::LEFT, Control::RIGHT);
  const bool isFullscreen = GENERATE(false, true);
  SaveData save;
  save.options.chosenScreenSize = 2;
  save.options.fullscreen = isFullscreen;
  save.options.ownSize = {.width = 2560, .height = 1040};
  OpenMenu open({}, save);
  open.OpenMode(Choice::SETTINGS);
  open.Press(Control::DOWN);
  open.Press(Control::DOWN);
  open.Press(key);
  CHECK(open.Settings().chosenScreenSize == 2);
  CHECK(!open.Settings().ownSize);
  CHECK(!open.Settings().fullscreen);
  // And then from one to the next.
  open.Press(key);
  CHECK(open.Settings().chosenScreenSize == (key == Control::RIGHT ? 0 : 1));
}

TEST_CASE("the last of the modes closes the menu for good") {
  OpenMenu open;
  open.OpenMode(Choice::EXIT);
  CHECK(open.Ending() == Event::EXIT);
}

TEST_CASE("the chosen model stands in front, and flies at the player") {
  OpenMenu open;
  open.Wait(TITLE);
  CHECK(Models(open.Menu(), PropKind::TITLE).size() == 1);
  open.Press(Control::BUTTON);
  open.Press(Control::RIGHT);
  open.Wait(60);
  std::vector<Prop> boxes = Models(open.Menu(), PropKind::MODE_BOX);
  REQUIRE(boxes.size() == 5);
  const auto nearest = [](const std::vector<Prop>& props) {
    return std::ranges::min_element(
               props, {}, [](const Prop& prop) { return prop.pose.position.z; })
        ->number;
  };
  CHECK(nearest(boxes) == 1);
  // Halfway around, the next one has come closer.
  open.Tick({Control::RIGHT});
  open.Wait(5);
  const auto before = boxes.at(2).pose.position;
  boxes = Models(open.Menu(), PropKind::MODE_BOX);
  CHECK(boxes.at(2).pose.position.z < before.z);
  open.Wait(50);
  open.Tick({Control::BUTTON});
  open.Wait(20);
  boxes = Models(open.Menu(), PropKind::MODE_BOX);
  REQUIRE(boxes.size() == 5);
  CHECK(nearest(boxes) == 2);
  CHECK(boxes.at(2).pose.position.y > 0.0f);
  CHECK(boxes.at(0).pose.position.y < 0.0f);
  // Then the boxes are gone and the stages there.
  open.Wait(40);
  CHECK(Models(open.Menu(), PropKind::MODE_BOX).empty());
  CHECK(Models(open.Menu(), PropKind::STAGE_BOARD).size() == 6);
}

TEST_CASE("the doors open on the menu and close behind it") {
  OpenMenu open;
  open.Tick();
  CHECK(open.Menu().DoorsAhead().AreShown());
  open.Wait(70);
  CHECK(!open.Menu().DoorsAhead().AreShown());
  // Left alone, on to the attract mode.
  while (open.CurrentPage() == Page::TITLE) {
    open.Wait(1);
  }
  CHECK(open.CurrentPage() == Page::TO_ATTRACT);
  open.Wait(10);
  CHECK(open.Menu().DoorsAhead().AreShown());
  CHECK(open.Ending() == Event::ATTRACT);
}

namespace {

  // On the last row of the settings, with everything open and a race on the
  // fourth stage picked last.
  OpenMenu OnDelete() {
    SaveData played;
    played.bestRanks.fill(Rank::F);
    OpenMenu open({}, played, {.course = {.stage = 3, .course = 2}});
    open.OpenMode(Choice::SETTINGS);
    open.Press(Control::UP);
    REQUIRE(open.Menu().ChosenRow() == Row::DELETE_SAVE);
    return open;
  }

}  // namespace

TEST_CASE("deleting the saved game is asked first, and starts on no") {
  OpenMenu open = OnDelete();
  CHECK(open.Menu().CurrentDeletion() == Deletion::NONE);
  // There is nothing to change to the left or the right.
  for (const Control control : {Control::LEFT, Control::RIGHT}) {
    CHECK(!open.Tick({control}));
    CHECK(!open.Menu().SoundStarted());
    CHECK(open.Menu().CurrentDeletion() == Deletion::NONE);
    open.Tick();
  }
  CHECK(!open.Press(Control::BUTTON));
  CHECK(open.Menu().CurrentDeletion() == Deletion::ASKED_NO);
  CHECK(open.CurrentPage() == Page::SETTINGS);
  // The rows wait behind it.
  open.Press(Control::UP);
  open.Press(Control::DOWN);
  CHECK(open.Menu().CurrentDeletion() == Deletion::ASKED_NO);
  CHECK(open.Menu().ChosenRow() == Row::DELETE_SAVE);
  // Each answer has its side, so that a swipe that rests on the screen, which
  // counts again and again, can't turn a no into a yes.
  open.Tick({Control::RIGHT});
  CHECK(!open.Menu().SoundStarted());
  CHECK(open.Menu().CurrentDeletion() == Deletion::ASKED_NO);
  open.Tick();
  for (int i = 0; i < 2; ++i) {
    open.Tick({Control::LEFT});
    CHECK(open.Menu().SoundStarted() ==
          (i == 0 ? std::optional(Sound::CURSOR) : std::nullopt));
    CHECK(open.Menu().CurrentDeletion() == Deletion::ASKED_YES);
    open.Wait(20);
  }
  for (int i = 0; i < 2; ++i) {
    open.Press(Control::RIGHT);
    CHECK(open.Menu().CurrentDeletion() == Deletion::ASKED_NO);
  }
}

TEST_CASE("quick taps don't run through the question") {
  OpenMenu open = OnDelete();
  // Four a second and faster: a tap on the left is the button at first, then
  // picks yes, then is the button again.
  constexpr int BETWEEN = 7;
  const auto tap = [&open](Control control) {
    const std::optional<Event> event = open.Tick({control});
    open.Wait(BETWEEN);
    return event;
  };
  CHECK(!tap(Control::BUTTON));
  REQUIRE(open.Menu().CurrentDeletion() == Deletion::ASKED_NO);
  CHECK(!tap(Control::LEFT));
  CHECK(open.Menu().CurrentDeletion() == Deletion::ASKED_NO);
  CHECK(!tap(Control::LEFT));
  CHECK(open.Menu().CurrentDeletion() == Deletion::ASKED_YES);
  CHECK(!tap(Control::BUTTON));
  CHECK(open.Menu().CurrentDeletion() == Deletion::ASKED_YES);
  CHECK(open.Menu().IsAskingToDelete());
}

TEST_CASE("no, and going back, delete nothing") {
  OpenMenu open = OnDelete();
  const Options before = open.Settings();
  open.Press(Control::BUTTON);
  // A button pressed twice too often picks no.
  CHECK(!open.Press(Control::BUTTON));
  CHECK(open.Menu().CurrentDeletion() == Deletion::NONE);
  // Going back leads to the page, also from yes.
  open.Press(Control::BUTTON);
  open.Press(Control::LEFT);
  REQUIRE(open.Menu().CurrentDeletion() == Deletion::ASKED_YES);
  CHECK(!open.Press(Control::BACK));
  CHECK(open.Menu().CurrentDeletion() == Deletion::NONE);
  CHECK(open.CurrentPage() == Page::SETTINGS);
  CHECK(open.Menu().ChosenRow() == Row::DELETE_SAVE);
  // Also when the button comes with it.
  open.Press(Control::BUTTON);
  open.Press(Control::LEFT);
  CHECK(!open.Tick({Control::BACK, Control::BUTTON}));
  CHECK(open.Menu().CurrentDeletion() == Deletion::NONE);
  open.Tick();
  // It starts on no each time.
  open.Press(Control::BUTTON);
  CHECK(open.Menu().CurrentDeletion() == Deletion::ASKED_NO);
  open.Press(Control::BACK);
  CHECK(open.Settings() == before);
  CHECK(open.Press(Control::BACK) == Event::SETTINGS_KEPT);
}

TEST_CASE("yes deletes the saved game, and the page says so until it is left") {
  OpenMenu open = OnDelete();
  open.Press(Control::BUTTON);
  open.Press(Control::LEFT);
  CHECK(open.Tick({Control::BUTTON}) == Event::SAVE_DELETED);
  CHECK(open.Menu().SoundStarted() == Sound::CONFIRM);
  CHECK(open.Menu().CurrentDeletion() == Deletion::DONE);
  CHECK(open.CurrentPage() == Page::SETTINGS);
  open.Wait(50);
  open.Press(Control::UP);
  CHECK(open.Menu().CurrentDeletion() == Deletion::DONE);
  CHECK(open.Press(Control::BACK) == Event::SETTINGS_KEPT);
  CHECK(open.Menu().CurrentDeletion() == Deletion::NONE);
  open.Wait(50);
  // The last pick went with it: Practice starts on the first course.
  open.Press(Control::LEFT);
  open.Press(Control::LEFT);
  REQUIRE(open.Menu().Chosen() == Choice::PRACTICE);
  open.Press(Control::BUTTON);
  CHECK(open.Menu().Setup().course == CourseNumber{});
}

TEST_CASE("the menu learns that not all of the saved game could go") {
  MenuScreen untouched;
  untouched.NoteDeletion(false);
  CHECK(untouched.CurrentDeletion() == Deletion::NONE);
  OpenMenu open = OnDelete();
  open.Press(Control::BUTTON);
  open.Press(Control::LEFT);
  REQUIRE(open.Press(Control::BUTTON) == Event::SAVE_DELETED);
  open.Note(true);
  CHECK(open.Menu().CurrentDeletion() == Deletion::DONE);
  open.Note(false);
  CHECK(open.Menu().CurrentDeletion() == Deletion::PARTLY);
  open.Wait(50);
  // It can be tried again.
  open.Press(Control::BUTTON);
  CHECK(open.Menu().CurrentDeletion() == Deletion::ASKED_NO);
}
