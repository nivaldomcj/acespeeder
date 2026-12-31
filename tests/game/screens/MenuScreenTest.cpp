#include "game/course/RaceSetup.hpp"
#include "game/player/Quality.hpp"
#include "game/screens/MenuScreen.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <optional>
#include <tuple>
#include <vector>

using ace::game::Control;
using ace::game::Controls;
using ace::game::ControlSet;
using ace::game::CourseNumber;
using ace::game::CourseSet;
using ace::game::Graphics;
using ace::game::MenuScreen;
using ace::game::Options;
using ace::game::Prop;
using ace::game::PropKind;
using ace::game::Quality;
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
using SettingsPage = ace::game::MenuScreen::SettingsPage;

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

    // From the title to a page of the settings, on its first row.
    void OpenSettings(SettingsPage page) {
      OpenMode(Choice::SETTINGS);
      for (int i = static_cast<int>(SettingsPage::GRAPHICS);
           i < static_cast<int>(page); ++i) {
        Press(Control::DOWN);
      }
      Press(Control::BUTTON);
      REQUIRE(menu.CurrentSettings() == page);
    }

    // Down to a row of the page.
    void GoTo(Row row) {
      const std::size_t rows = menu.Rows(save.options).size();
      for (std::size_t i = 0; i < rows && menu.ChosenRow() != row; ++i) {
        Press(Control::DOWN);
      }
      REQUIRE(menu.ChosenRow() == row);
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

TEST_CASE("the settings are a short list that leads to their pages") {
  OpenMenu open;
  open.OpenMode(Choice::SETTINGS);
  REQUIRE(open.CurrentPage() == Page::SETTINGS);
  CHECK(open.Menu().CurrentSettings() == SettingsPage::LIST);
  CHECK(open.Menu().Rows(open.Settings()) ==
        std::vector{Row::TO_GRAPHICS, Row::TO_SCREEN,
                    Row::TO_SOUND_AND_CONTROLS, Row::DELETE_SAVE});
  const Options before = open.Settings();
  for (const auto& [row, page, first] : {
           std::tuple(Row::TO_GRAPHICS, SettingsPage::GRAPHICS, Row::QUALITY),
           std::tuple(Row::TO_SCREEN, SettingsPage::SCREEN, Row::DISPLAY),
           std::tuple(Row::TO_SOUND_AND_CONTROLS,
                      SettingsPage::SOUND_AND_CONTROLS, Row::MUSIC),
       }) {
    CAPTURE(static_cast<int>(row));
    REQUIRE(open.Menu().ChosenRow() == row);
    // To the left and the right there is nothing.
    for (const Control control : {Control::LEFT, Control::RIGHT}) {
      open.Tick({control});
      CHECK(!open.Menu().SoundStarted());
      CHECK(open.Menu().CurrentSettings() == SettingsPage::LIST);
      open.Tick();
    }
    open.Tick({Control::BUTTON});
    CHECK(open.Menu().SoundStarted() == Sound::CONFIRM);
    CHECK(open.Menu().CurrentSettings() == page);
    CHECK(open.Menu().ChosenRow() == first);
    open.Wait(50);
    // The board stays where it is, and going back leads to the same row.
    CHECK(open.CurrentPage() == Page::SETTINGS);
    CHECK(open.Tick({Control::BACK}) == Event::SETTINGS_KEPT);
    CHECK(open.Menu().SoundStarted() == Sound::BACK);
    CHECK(open.CurrentPage() == Page::SETTINGS);
    CHECK(open.Menu().CurrentSettings() == SettingsPage::LIST);
    CHECK(open.Menu().ChosenRow() == row);
    open.Wait(50);
    open.Press(Control::DOWN);
  }
  CHECK(open.Settings() == before);
  CHECK(open.Menu().ChosenRow() == Row::DELETE_SAVE);
  open.Press(Control::DOWN);
  CHECK(open.Menu().ChosenRow() == Row::TO_GRAPHICS);
  open.Press(Control::UP);
  CHECK(open.Menu().ChosenRow() == Row::DELETE_SAVE);
  CHECK(open.Press(Control::BACK) == Event::SETTINGS_KEPT);
  CHECK(open.CurrentPage() == Page::MODES);
  CHECK(open.Menu().ChosenRow() == Row::TO_GRAPHICS);
}

TEST_CASE("quick taps don't run through a page of the settings") {
  OpenMenu open;
  open.OpenMode(Choice::SETTINGS);
  const Options before = open.Settings();
  open.Tick({Control::BUTTON});
  open.Tick();
  // It would change the first row.
  open.Tick({Control::BUTTON});
  open.Wait(20);
  CHECK(open.Menu().CurrentSettings() == SettingsPage::GRAPHICS);
  CHECK(open.Settings() == before);
  // Nor back out of the settings.
  open.Tick({Control::BACK});
  open.Tick();
  open.Tick({Control::BACK});
  open.Wait(20);
  CHECK(open.CurrentPage() == Page::SETTINGS);
}

TEST_CASE("on the settings' pages the button changes a row as Left does") {
  const auto page = GENERATE(SettingsPage::GRAPHICS, SettingsPage::SCREEN,
                             SettingsPage::SOUND_AND_CONTROLS);
  OpenMenu open;
  OpenMenu other;
  for (OpenMenu* const menu : {&open, &other}) {
    menu->OpenSettings(page);
  }
  const Row first = open.Menu().ChosenRow();
  const std::size_t rows = open.Menu().Rows(open.Settings()).size();
  for (std::size_t i = 0; i < rows; ++i) {
    CAPTURE(static_cast<int>(open.Menu().ChosenRow()));
    const Options before = open.Settings();
    open.Tick({Control::BUTTON});
    CHECK(open.Menu().SoundStarted() == Sound::CURSOR);
    open.Tick();
    other.Press(Control::LEFT);
    CHECK(open.Settings() != before);
    CHECK(open.Settings() == other.Settings());
    // The page stays.
    CHECK(open.Menu().CurrentSettings() == page);
    open.Press(Control::DOWN);
    other.Press(Control::DOWN);
    REQUIRE(open.Menu().ChosenRow() == other.Menu().ChosenRow());
  }
  CHECK(open.Menu().ChosenRow() == first);
}

namespace {

  // On one of the settings' pages, this row turns that on and off, whichever
  // way, and nothing else.
  void CheckSwitch(SettingsPage page, Row row,
                   const std::function<bool&(Options&)>& setting) {
    CAPTURE(static_cast<int>(row));
    OpenMenu open;
    open.OpenSettings(page);
    open.GoTo(row);
    const Options before = open.Settings();
    Options after = before;
    setting(after) = !setting(after);
    for (const Control control : {Control::RIGHT, Control::LEFT}) {
      open.Press(control);
      CHECK(open.Settings() == after);
      open.Press(control);
      CHECK(open.Settings() == before);
    }
  }

}  // namespace

TEST_CASE("each switch of the settings goes on and off, whichever way") {
  using enum SettingsPage;
  const auto graphics = [](Row row, bool Graphics::* setting) {
    CheckSwitch(SettingsPage::GRAPHICS, row,
                [setting](Options& options) -> bool& {
                  return options.graphics.*setting;
                });
  };
  graphics(Row::TEXTURES, &Graphics::enlargedTextures);
  graphics(Row::SKY_LIGHT, &Graphics::skyLight);
  graphics(Row::REFLECTIONS, &Graphics::reflections);
  graphics(Row::DAMAGE_SMOKE, &Graphics::damageSmoke);
  graphics(Row::GLOW, &Graphics::glow);
  const auto other = [](SettingsPage page, Row row, bool Options::* setting) {
    CheckSwitch(page, row, [setting](Options& options) -> bool& {
      return options.*setting;
    });
  };
  other(SCREEN, Row::DISPLAY, &Options::fullscreen);
  other(SCREEN, Row::START_MAXIMIZED, &Options::startsMaximized);
  other(SCREEN, Row::PICTURE, &Options::widePicture);
  other(SCREEN, Row::MAP, &Options::showsMap);
  other(SCREEN, Row::SKIP_INTRO, &Options::skipsIntro);
  other(SOUND_AND_CONTROLS, Row::MUSIC, &Options::music);
  other(SOUND_AND_CONTROLS, Row::SOUND_EFFECTS, &Options::soundEffects);
  other(SOUND_AND_CONTROLS, Row::VIBRATION, &Options::vibration);
}

TEST_CASE("the sky, the scenery and the searchlights each go by themselves") {
  using ace::game::Detail;
  OpenMenu open;
  open.OpenSettings(SettingsPage::GRAPHICS);
  open.GoTo(Row::SKY);
  open.Press(Control::RIGHT);
  CHECK(DetailOf(open.Settings().graphics) == Detail{.sky = false});
  open.GoTo(Row::SEARCHLIGHTS);
  open.Press(Control::RIGHT);
  CHECK(DetailOf(open.Settings().graphics) ==
        Detail{.sky = false, .lights = false});
  open.GoTo(Row::SCENERY);
  open.Press(Control::LEFT);
  CHECK(DetailOf(open.Settings().graphics) ==
        Detail{.sky = false, .objects = false, .lights = false});
  open.GoTo(Row::SKY);
  open.Press(Control::LEFT);
  CHECK(DetailOf(open.Settings().graphics) ==
        Detail{.objects = false, .lights = false});
}

TEST_CASE("the smooth edges and the shadows go through their kinds") {
  using ace::game::Shadows;
  using ace::game::SpeedEffects;
  OpenMenu open;
  open.OpenSettings(SettingsPage::GRAPHICS);
  open.GoTo(Row::SMOOTHING);
  REQUIRE(open.Settings().graphics.smoothing == 1);
  for (const int right : {2, 0, 1}) {
    open.Press(Control::RIGHT);
    CHECK(open.Settings().graphics.smoothing == right);
  }
  for (const int left : {0, 2, 1}) {
    open.Press(Control::LEFT);
    CHECK(open.Settings().graphics.smoothing == left);
  }
  open.GoTo(Row::SHADOWS);
  REQUIRE(open.Settings().graphics.shadows == Shadows::MACHINES);
  for (const Shadows right :
       {Shadows::EVERYTHING, Shadows::OFF, Shadows::LEGACY, Shadows::SOFT}) {
    open.Press(Control::RIGHT);
    CHECK(open.Settings().graphics.shadows == right);
  }
  for (const Shadows left :
       {Shadows::LEGACY, Shadows::OFF, Shadows::EVERYTHING}) {
    open.Press(Control::LEFT);
    CHECK(open.Settings().graphics.shadows == left);
  }
  open.GoTo(Row::SPEED_EFFECTS);
  REQUIRE(open.Settings().graphics.speedEffects == SpeedEffects::SOFT);
  for (const SpeedEffects right :
       {SpeedEffects::STRONG, SpeedEffects::OFF, SpeedEffects::SOFT}) {
    open.Press(Control::RIGHT);
    CHECK(open.Settings().graphics.speedEffects == right);
  }
  open.Press(Control::LEFT);
  CHECK(open.Settings().graphics.speedEffects == SpeedEffects::OFF);
}

TEST_CASE("the quality goes through the presets") {
  OpenMenu open;
  open.OpenSettings(SettingsPage::GRAPHICS);
  REQUIRE(open.Menu().ChosenRow() == Row::QUALITY);
  REQUIRE(QualityOf(open.Settings().graphics) == Quality::HIGH);
  for (const Quality right : {
           Quality::ULTRA,
           Quality::ORIGINAL,
           Quality::LOW,
           Quality::MEDIUM,
           Quality::HIGH,
       }) {
    open.Press(Control::RIGHT);
    CHECK(QualityOf(open.Settings().graphics) == right);
  }
  open.Press(Control::LEFT);
  CHECK(QualityOf(open.Settings().graphics) == Quality::MEDIUM);
}

TEST_CASE("a graphics setting changed by hand is custom, and comes back") {
  OpenMenu open;
  open.OpenSettings(SettingsPage::GRAPHICS);
  open.GoTo(Row::REFLECTIONS);
  open.Press(Control::RIGHT);
  const Graphics own = open.Settings().graphics;
  CHECK(QualityOf(own) == Quality::CUSTOM);
  open.GoTo(Row::QUALITY);
  // On to the presets, from their first, and round to the player's own.
  for (int i = 0; i < ace::game::PRESETS; ++i) {
    open.Press(Control::RIGHT);
    CHECK(static_cast<int>(QualityOf(open.Settings().graphics)) == i);
  }
  open.Press(Control::RIGHT);
  CHECK(open.Settings().graphics == own);
  // The other way they are next to the last preset.
  open.Press(Control::LEFT);
  CHECK(QualityOf(open.Settings().graphics) == Quality::ULTRA);
  // Also in the next menu, as after a race or a new start.
  SaveData save;
  save.options = open.Settings();
  OpenMenu next({}, save);
  next.OpenSettings(SettingsPage::GRAPHICS);
  next.Press(Control::RIGHT);
  CHECK(next.Settings().graphics == own);
}

TEST_CASE("own graphics that are a preset's don't stand beside it") {
  // As written into the settings by hand: they would end the circle.
  SaveData save;
  save.options.graphics = PresetOf(Quality::ULTRA);
  save.options.ownGraphics = PresetOf(Quality::HIGH);
  OpenMenu open({}, save);
  open.OpenSettings(SettingsPage::GRAPHICS);
  open.Press(Control::RIGHT);
  CHECK(QualityOf(open.Settings().graphics) == Quality::ORIGINAL);
}

TEST_CASE("only a window has a row on how it starts") {
  SaveData save;
  save.options.fullscreen = true;
  OpenMenu open({}, save);
  open.OpenSettings(SettingsPage::SCREEN);
  CHECK(open.Menu().Rows(save.options) ==
        std::vector{Row::DISPLAY, Row::SCREEN_SIZE, Row::PICTURE, Row::CAMERA,
                    Row::MAP, Row::SKIP_INTRO});
  // Back in a window, it is there again.
  open.Press(Control::RIGHT);
  CHECK(!open.Settings().fullscreen);
  CHECK(open.Menu().Rows(open.Settings()) ==
        std::vector{Row::DISPLAY, Row::SCREEN_SIZE, Row::START_MAXIMIZED,
                    Row::PICTURE, Row::CAMERA, Row::MAP, Row::SKIP_INTRO});
}

TEST_CASE("the camera goes through its four views, either way") {
  OpenMenu open;
  open.OpenSettings(SettingsPage::SCREEN);
  open.GoTo(Row::CAMERA);
  // From the one that every race of the original starts with.
  REQUIRE(open.Settings().cameraView == 1);
  for (const int right : {2, 3, 0, 1}) {
    open.Press(Control::RIGHT);
    CHECK(open.Settings().cameraView == right);
  }
  for (const int left : {0, 3}) {
    open.Press(Control::LEFT);
    CHECK(open.Settings().cameraView == left);
  }
}

TEST_CASE("the row chosen can go when the window turns fullscreen") {
  OpenMenu open;
  open.OpenSettings(SettingsPage::SCREEN);
  open.GoTo(Row::START_MAXIMIZED);
  open.Change().fullscreen = true;
  open.Tick();
  CHECK(open.Menu().ChosenRow() == Row::DISPLAY);
}

TEST_CASE("a phone has no window to set") {
  MenuScreen menu({}, STAGES, false);
  SaveData save;
  Controls controls;
  const auto press = [&](Control control) {
    constexpr int LISTENS_AGAIN = 50;
    for (int i = 0; i < LISTENS_AGAIN; ++i) {
      controls.Advance(i == 0 ? ControlSet{control} : ControlSet{});
      menu.Advance(controls, {}, save);
    }
  };
  // Through the title, and to the settings, the last but one.
  for (int i = 0; i < 2; ++i) {
    press(Control::BACK);
  }
  press(Control::BUTTON);
  press(Control::LEFT);
  press(Control::LEFT);
  press(Control::BUTTON);
  REQUIRE(menu.CurrentPage() == Page::SETTINGS);
  press(Control::DOWN);
  press(Control::BUTTON);
  REQUIRE(menu.CurrentSettings() == SettingsPage::SCREEN);
  CHECK(menu.Rows(save.options) ==
        std::vector{Row::PICTURE, Row::CAMERA, Row::MAP, Row::SKIP_INTRO});
  CHECK(menu.ChosenRow() == Row::PICTURE);
}

TEST_CASE("from any other size the window goes back to the one picked last") {
  const Control key = GENERATE(Control::LEFT, Control::RIGHT);
  const bool isFullscreen = GENERATE(false, true);
  SaveData save;
  save.options.chosenScreenSize = 2;
  save.options.fullscreen = isFullscreen;
  save.options.ownSize = {.width = 2560, .height = 1040};
  OpenMenu open({}, save);
  open.OpenSettings(SettingsPage::SCREEN);
  open.GoTo(Row::SCREEN_SIZE);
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
