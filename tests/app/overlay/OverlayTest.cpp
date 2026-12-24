#include "MadeTexts.hpp"
#include "app/display/PictureFrame.hpp"
#include "app/overlay/Overlay.hpp"
#include "game/GamePlayer.hpp"
#include "game/MadeCourse.hpp"
#include "game/MadeRace.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_all.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

using ace::app::Overlay;
using ace::app::PictureFrame;
using ace::app::Sheet;
using ace::app::SheetPart;
using ace::assets::GameText;
using ace::assets::Text;
using ace::game::Control;
using ace::game::Controls;
using ace::game::ControlSet;
using ace::game::Course;
using ace::game::CourseDemoScreen;
using ace::game::CourseRecord;
using ace::game::CourseSet;
using ace::game::MenuScreen;
using ace::game::RaceMode;
using ace::game::RaceScreen;
using ace::game::RaceSetup;
using ace::game::SaveData;
using ace::render::Align;
using ace::render::Rectangle;
using ace::render::TextLine;
using ace::tests::Race;
using Choice = ace::game::MenuScreen::Choice;
using Phase = ace::game::RaceScreen::Phase;
using EndingStep = ace::game::RaceScreen::EndingStep;
using ResultStep = ace::game::RaceScreen::ResultStep;

namespace {

  const GameText& Texts() {
    static const GameText TEXTS{ace::tests::MadeTexts()};
    return TEXTS;
  }

  // The line with exactly this text, if there is just one.
  std::optional<TextLine> LineOf(const Overlay& overlay,
                                 const std::string& text) {
    std::optional<TextLine> found;
    for (const TextLine& line : overlay.lines) {
      if (line.text == text) {
        REQUIRE(!found);
        found = line;
      }
    }
    return found;
  }

  bool Has(const Overlay& overlay, Text key) {
    return LineOf(overlay, Texts().Get(key)).has_value();
  }

  bool Has(const Overlay& overlay, Text key, const std::vector<int>& numbers) {
    return LineOf(overlay, Texts().Get(key, numbers)).has_value();
  }

  // Which cell of a sheet of this width stands at a place.
  std::optional<int> CellAt(const Overlay& overlay, Sheet sheet, float width,
                            float x, float y) {
    const auto found =
        std::ranges::find_if(overlay.pictures, [&](const SheetPart& part) {
          return part.sheet == sheet && part.to.left == x && part.to.top == y;
        });
    return found == overlay.pictures.end()
               ? std::nullopt
               : std::optional(static_cast<int>(found->from.left / width));
  }

  std::optional<int> LargeAt(const Overlay& overlay, float x, float y) {
    return CellAt(overlay, Sheet::LARGE_DIGITS, 32.0f, x, y);
  }

  std::optional<int> SmallAt(const Overlay& overlay, float x, float y) {
    return CellAt(overlay, Sheet::SMALL_DIGITS, 20.0f, x, y);
  }

  std::ptrdiff_t Count(const Overlay& overlay, Sheet sheet) {
    return std::ranges::count(overlay.pictures, sheet, &SheetPart::sheet);
  }

  // How far to the right each picture and then each line of an overlay is
  // from where it is in another one, which shows the same.
  std::vector<float> Moves(const Overlay& from, const Overlay& to) {
    REQUIRE(from.pictures.size() == to.pictures.size());
    REQUIRE(from.lines.size() == to.lines.size());
    std::vector<float> moves;
    for (std::size_t i = 0; i < from.pictures.size(); ++i) {
      const SheetPart& before = from.pictures.at(i);
      SheetPart after = to.pictures.at(i);
      moves.push_back(after.to.left - before.to.left);
      after.to.left = before.to.left;
      after.to.right -= moves.back();
      CHECK(after == before);
    }
    for (std::size_t i = 0; i < from.lines.size(); ++i) {
      TextLine after = to.lines.at(i);
      moves.push_back(after.x - from.lines.at(i).x);
      after.x = from.lines.at(i).x;
      CHECK(after == from.lines.at(i));
    }
    return moves;
  }

  // A wide picture's: 100 units more on each side.
  PictureFrame Wide() {
    return {.margin = 100.0f, .room = {-100.0f, 740.0f}};
  }

  // A race and its overlay.
  struct Shown {
    explicit Shown(const Course& course, const RaceSetup& setup = {})
        : setup(setup), race(course, setup) {}

    [[nodiscard]] Overlay Now(const CourseRecord& record = {},
                              const PictureFrame& frame = {}) const {
      return ace::app::RaceOverlay(race.Screen(), race.TheCourse(), setup,
                                   record, Texts(), 1.0f, frame);
    }

    RaceSetup setup;
    Race race;
  };

  // The menu, and what it shows.
  class Menu {
  public:
    explicit Menu(const SaveData& save = {}) : save(save) {
      Wait(60);
    }

    void Wait(int ticks = 50) {
      for (int i = 0; i < ticks; ++i) {
        Tick({});
      }
    }

    void Press(Control control) {
      Tick({control});
      Wait();
    }

    void OpenSettings() {
      Press(Control::BUTTON);
      for (int i = 0; i < static_cast<int>(Choice::SETTINGS); ++i) {
        Press(Control::RIGHT);
      }
      Press(Control::BUTTON);
    }

    [[nodiscard]] Overlay Now() const {
      return ace::app::MenuOverlay(menu, replays, save, Texts(), 1.0f);
    }

    [[nodiscard]] const MenuScreen& Screen() const {
      return menu;
    }

  private:
    void Tick(const ControlSet& held) {
      controls.Advance(held);
      static_cast<void>(menu.Advance(controls, replays, save));
    }

    SaveData save;
    CourseSet replays = CourseSet{}.set(1);
    MenuScreen menu;
    Controls controls;
  };

}  // namespace

TEST_CASE("the remix's stages have its name and count from 1 again") {
  std::array<std::string, ace::assets::TEXT_COUNT> words =
      ace::tests::MadeTexts();
  words.at(static_cast<std::size_t>(Text::MENU_STAGE_NUMBER)) = "Stage %d";
  words.at(static_cast<std::size_t>(Text::MENU_STAGE_NEEDED)) =
      "First : Stage%d done";
  words.at(static_cast<std::size_t>(Text::RACE_STAGE)) = "Stage %d-%d";
  const GameText texts(words);
  using ace::app::StageText;
  CHECK(StageText(texts, Text::MENU_STAGE_NUMBER, 5) == "Stage 6");
  CHECK(StageText(texts, Text::MENU_STAGE_NUMBER, 6) == "Remix 1");
  CHECK(StageText(texts, Text::MENU_STAGE_NEEDED, 5) == "First : Stage6 done");
  CHECK(StageText(texts, Text::MENU_STAGE_NEEDED, 7) == "First : Remix2 done");
  CHECK(StageText(texts, Text::RACE_STAGE, 0, 3) == "Stage 1-4");
  CHECK(StageText(texts, Text::RACE_STAGE, 8, 3) == "Remix 3-4");
}

TEST_CASE("the fly-by shows the course and its best times") {
  Shown shown(ace::tests::StraightCourse(),
              {.course = {.stage = 2, .course = 4}});
  shown.race.Tick();
  Overlay overlay = shown.Now({.raceTime = 71.04, .lap = 17.25});
  CHECK(overlay.lines.size() == 3);
  CHECK(Has(overlay, Text::RACE_STAGE, {3, 5}));
  // Hundredths below 10 have a text of their own.
  CHECK(Has(overlay, Text::RACE_BEST_TIME_ZERO, {71, 4}));
  CHECK(Has(overlay, Text::RACE_BEST_LAP, {17, 25}));
  CHECK(overlay.pictures.empty());
  // Then the word Start comes.
  shown.race.Hold({}, 100);
  overlay = shown.Now();
  REQUIRE(overlay.pictures.size() == 1);
  CHECK(overlay.pictures.front().sheet == Sheet::WORDS);
}

TEST_CASE("the race shows its time, place, lap, power and machines") {
  Course course = ace::tests::StraightCourse();
  course.baseTime = 123.45;
  Shown shown(course, {.retries = 3, .power = 80.0f});
  shown.race.FlyBy();
  shown.race.Hold({}, 30);
  REQUIRE(shown.race.Screen().CurrentPhase() == Phase::RACE);
  const Overlay overlay = shown.Now();
  const double left = shown.race.Screen().Clock().TimeLeft(course);
  const auto hundredths = static_cast<int>(left * 100.0);
  CHECK(LargeAt(overlay, 20.0f, 40.0f) == hundredths / 10'000 % 10);
  CHECK(LargeAt(overlay, 50.0f, 40.0f) == hundredths / 1000 % 10);
  CHECK(LargeAt(overlay, 80.0f, 40.0f) == hundredths / 100 % 10);
  CHECK(SmallAt(overlay, 112.0f, 51.0f) == hundredths / 10 % 10);
  CHECK(SmallAt(overlay, 132.0f, 51.0f) == hundredths % 10);
  CHECK(LargeAt(overlay, 20.0f, 90.0f) ==
        shown.race.Screen().PlaceInRace(course));
  CHECK(SmallAt(overlay, 60.0f, 101.0f) == 8);
  CHECK(LargeAt(overlay, 20.0f, 140.0f) == 1);
  CHECK(SmallAt(overlay, 60.0f, 151.0f) == course.laps);
  CHECK(SmallAt(overlay, 140.0f, 450.0f) == 3);
  CHECK(Count(overlay, Sheet::LABELS) == 3);
  CHECK(Count(overlay, Sheet::MACHINES) == 1);
  // 2 units of the bar for each point of power.
  const auto bar =
      std::ranges::find(overlay.pictures, Sheet::POWER, &SheetPart::sheet);
  REQUIRE(bar != overlay.pictures.end());
  const float power = shown.race.Screen().PlayersCar().State().power;
  CHECK(bar->from.left == std::trunc(210.0f - 2.0f * power));
  CHECK(bar->from.right - bar->from.left == 200.0f);
  CHECK(overlay.lines.empty());
}

TEST_CASE("in a wide picture the race's display goes along with its sides") {
  constexpr float LEFT = -100.0f;
  constexpr float RIGHT = 100.0f;
  Shown shown(ace::tests::StraightCourse(), {.retries = 3});
  shown.race.Tick();
  // The course's name on the left, its best times on the right.
  CHECK(Moves(shown.Now(), shown.Now({}, Wide())) ==
        std::vector{LEFT, RIGHT, RIGHT});
  // The word Start, which comes first, stays in the middle.
  shown.race.Hold({}, 100);
  CHECK(Moves(shown.Now(), shown.Now({}, Wide())) ==
        std::vector{0.0f, LEFT, RIGHT, RIGHT});
  shown.race.FlyBy();
  shown.race.Hold({}, 60);
  const std::vector<float> moves = Moves(shown.Now(), shown.Now({}, Wide()));
  // The power on the right; the time, the place, the lap and the machines
  // left on the left.
  CHECK(std::ranges::count(moves, RIGHT) == 1);
  CHECK(moves.front() == RIGHT);
  CHECK(std::ranges::count(moves, LEFT) == 16);
  CHECK(moves.size() == 17);
}

TEST_CASE("a replay's label is on the right of a wide picture") {
  const Course course = ace::tests::StraightCourse();
  RaceSetup setup{.mode = RaceMode::REPLAY};
  Race race(course, setup, 1, ace::tests::DrivenOn(course, 1));
  race.FlyBy();
  race.Hold({}, 60);
  const auto now = [&](const PictureFrame& frame) {
    return ace::app::RaceOverlay(race.Screen(), course, setup, {}, Texts(),
                                 1.0f, frame);
  };
  CHECK(Moves(now({}), now(Wide())).back() == 100.0f);
}

TEST_CASE("the race's display makes way for the buttons as one") {
  Shown shown(ace::tests::StraightCourse(), {.retries = 3});
  shown.race.FlyBy();
  shown.race.Hold({}, 60);
  // Over the time and the place, but not over the lap below them.
  constexpr Rectangle BUTTON{
      .left = 20.0f,
      .top = 20.0f,
      .right = 64.0f,
      .bottom = 80.0f,
  };
  const PictureFrame frame{.room = {0.0f, 640.0f, {BUTTON}}};
  const std::vector<float> moves = Moves(shown.Now(), shown.Now({}, frame));
  CHECK(std::ranges::count(moves, 64.0f) == 14);
  // The power and the machines left stay.
  CHECK(std::ranges::count(moves, 0.0f) == 3);
}

TEST_CASE("no touch button lies over a part of the race's display") {
  using ace::platform::Touches;
  using ace::platform::WindowShape;
  static constexpr std::array SCREENS{
      // Phones, new and old, and two tablets.
      WindowShape{
          .width = 874,
          .height = 402,
          .left = 62,
          .right = 62,
          .bottom = 21,
      },
      WindowShape{.width = 915, .height = 412, .left = 40, .bottom = 24},
      WindowShape{.width = 667, .height = 375},
      WindowShape{.width = 1210, .height = 834, .top = 32, .bottom = 20},
      WindowShape{.width = 1024, .height = 768, .top = 24},
  };
  const WindowShape& window = GENERATE(from_range(SCREENS));
  const bool isWide = GENERATE(false, true);
  CAPTURE(window.width, isWide);
  const auto width = static_cast<std::uint32_t>(window.width);
  const auto height = static_cast<std::uint32_t>(window.height);
  Touches touches(true);
  touches.SetWindow(window, ace::app::PictureAspect(isWide, width, height));

  Shown shown(ace::tests::StraightCourse(), {.retries = 3});
  shown.race.Tick();
  const auto check = [&](bool isRacing) {
    static_cast<void>(
        touches.TakeControls({.isDriving = true, .canPause = isRacing}));
    const std::vector<Touches::Shown> buttons = touches.ShownButtons();
    REQUIRE(buttons.size() == (isRacing ? 5 : 4));
    const PictureFrame frame =
        ace::app::FrameIn(isWide, width, height, window, buttons);
    Overlay now = shown.Now({}, frame);
    AddFrameRate(now, 120, frame.room);
    const float unit =
        window.width / static_cast<float>(width) * frame.scale.across;
    const float left = (window.width - 480.0f * frame.aspect * unit) / 2.0f;
    const float top = (window.height - 480.0f * unit) / 2.0f;
    const auto isFree = [&](const Rectangle& place) {
      return std::ranges::none_of(buttons, [&](const Touches::Shown& button) {
        const ace::platform::ButtonPlace& at = button.place;
        const float x = left + frame.margin * unit;
        // Less than a pixel is no matter.
        constexpr float SLACK = 0.5f;
        return x + place.left * unit < at.left + at.size - SLACK &&
               x + place.right * unit > at.left + SLACK &&
               top + place.top * unit < at.top + at.size - SLACK &&
               top + place.bottom * unit > at.top + SLACK;
      });
    };
    for (const SheetPart& part : now.pictures) {
      CAPTURE(part.to.left, part.to.top);
      CHECK(isFree(part.to));
    }
    for (const TextLine& line : now.lines) {
      // At least three letters' worth on from where it stands.
      const float way = line.align == Align::RIGHT ? -3.0f : 3.0f;
      const float end = line.x + way * line.size;
      CAPTURE(line.text);
      CHECK(isFree({
          .left = std::min(line.x, end),
          .top = line.y,
          .right = std::max(line.x, end),
          .bottom = line.y + 2.0f * line.size,
      }));
    }
  };
  check(false);
  shown.race.FlyBy();
  shown.race.Hold({}, 60);
  check(true);
}

TEST_CASE("the frame rate stands in the bottom right corner") {
  const auto rate = [](const PictureFrame& frame) {
    Overlay overlay;
    AddFrameRate(overlay, 165, frame.room);
    // Over its shadow, for the sky can be as white as the letters.
    REQUIRE(overlay.lines.size() == 2);
    const TextLine& shadow = overlay.lines.front();
    const TextLine& line = overlay.lines.back();
    CHECK(shadow.text == line.text);
    CHECK(shadow.color.green < 0.1f);
    CHECK(shadow.x > line.x);
    CHECK(shadow.y > line.y);
    CHECK(shadow.align == line.align);
    CHECK(line.text == "165 FPS");
    CHECK(line.color == ace::render::WHITE);
    CHECK(line.align == Align::RIGHT);
    return line;
  };
  const TextLine line = rate({});
  CHECK(line.x > 620.0f);
  CHECK(line.x < 640.0f);
  CHECK(line.y > 440.0f);
  CHECK(line.y + 2.0f * line.size < 480.0f);
  // A wide picture's corner is farther to the right.
  CHECK(rate(Wide()).x == line.x + Wide().room.Right(0.0f, 480.0f) - 640.0f);
  // Beside a button that is there, not under it.
  constexpr Rectangle BUTTON{
      .left = 500.0f,
      .top = 400.0f,
      .right = 640.0f,
      .bottom = 480.0f,
  };
  CHECK(rate({.room = {0.0f, 640.0f, {BUTTON}}}).x < 500.0f);
}

TEST_CASE("the frame rate stands clear of the race's display") {
  const RaceMode mode = GENERATE(RaceMode::RACING, RaceMode::REPLAY);
  Overlay rate;
  AddFrameRate(rate, 165);
  const TextLine& line = rate.lines.back();
  // A letter is at most as wide as its cell is high.
  const float left = line.x - 7.0f * 2.0f * line.size;

  Shown shown(ace::tests::StraightCourse(), {.mode = mode, .retries = 3});
  const auto check = [&] {
    const Overlay now = shown.Now();
    for (const SheetPart& part : now.pictures) {
      CAPTURE(part.to.left, part.to.top);
      CHECK((part.to.bottom <= line.y || part.to.right <= left));
    }
    for (const TextLine& other : now.lines) {
      CAPTURE(other.text);
      CHECK(other.y + 2.0f * other.size <= line.y);
    }
  };
  shown.race.Tick();
  check();
  shown.race.FlyBy();
  shown.race.Hold({}, 60);
  check();
}

TEST_CASE("the pause, the results and the menu stay in the middle") {
  Shown shown(ace::tests::StraightCourse(), {.retries = 3});
  shown.race.FlyBy();
  shown.race.Hold({}, 60);
  shown.race.Hold({Control::BACK}, 2);
  REQUIRE(shown.race.Screen().CurrentPhase() == Phase::PAUSE);
  for (const float move : Moves(shown.Now(), shown.Now({}, Wide()))) {
    CHECK(move == 0.0f);
  }
  Shown finished(ace::tests::StraightCourse());
  finished.race.DriveToTheEnd();
  finished.race.Through(ResultStep::GOAL);
  REQUIRE(finished.race.Screen().CurrentResultStep() == ResultStep::FIGURES);
  for (const float move : Moves(finished.Now(), finished.Now({}, Wide()))) {
    CHECK(move == 0.0f);
  }
}

TEST_CASE("Practice shows no machines, and a replay a label for the power") {
  const Course course = ace::tests::StraightCourse();
  Shown practice(course, {.mode = RaceMode::PRACTICE});
  practice.race.FlyBy();
  practice.race.Tick();
  CHECK(Count(practice.Now(), Sheet::MACHINES) == 0);
  CHECK(Count(practice.Now(), Sheet::POWER) == 1);

  RaceSetup setup{.mode = RaceMode::REPLAY};
  Race race(course, setup, 1, ace::tests::DrivenOn(course, 1));
  race.FlyBy();
  int own = 0;
  int name = 0;
  for (int tick = 0; tick < 91; ++tick) {
    race.Tick();
    const Overlay overlay =
        ace::app::RaceOverlay(race.Screen(), course, setup, {}, Texts(), 1.0f);
    CHECK(Count(overlay, Sheet::POWER) == 0);
    own += Has(overlay, Text::RACE_REPLAY) ? 1 : 0;
    name += Has(overlay, Text::GAME_NAME) ? 1 : 0;
  }
  // They take turns.
  CHECK(own + name == 91);
  CHECK(std::abs(own - name) <= 3);
}

TEST_CASE("the pause marks the choice, which blinks") {
  Shown shown(ace::tests::RingCourse());
  shown.race.FlyBy();
  shown.race.Press(Control::BACK);
  int marked = 0;
  for (int tick = 0; tick < 24; ++tick) {
    shown.race.Tick();
    const Overlay overlay = shown.Now();
    REQUIRE(overlay.lines.size() == 3);
    CHECK(overlay.pictures.empty());
    CHECK(Has(overlay, Text::PAUSE_TITLE));
    CHECK(Has(overlay, Text::PAUSE_RETURN));
    marked += Has(overlay, Text::PAUSE_CONTINUE_GAME_SELECTED) ? 1 : 0;
  }
  CHECK(marked >= 11);
  CHECK(marked <= 13);
  shown.race.Press(Control::RIGHT);
  bool isMarked = false;
  for (int tick = 0; tick < 12; ++tick) {
    shown.race.Tick();
    CHECK(Has(shown.Now(), Text::PAUSE_CONTINUE_GAME));
    isMarked = isMarked || Has(shown.Now(), Text::PAUSE_RETURN_SELECTED);
  }
  CHECK(isMarked);
}

TEST_CASE("the results show the figures, then ask, then name what is next") {
  Shown shown(ace::tests::StraightCourse());
  shown.race.DriveToTheEnd();
  const RaceScreen& race = shown.race.Screen();
  REQUIRE(race.CurrentResultStep() == ResultStep::GOAL);
  // The last lap's time blinks under the word.
  int lapShown = 0;
  while (race.CurrentResultStep() == ResultStep::GOAL) {
    const Overlay overlay = shown.Now();
    CHECK(overlay.lines.size() <= 1);
    lapShown += static_cast<int>(overlay.lines.size());
    shown.race.Tick();
  }
  // On for 90 of its 150 units of the screen's clock, 1.65 a tick.
  CHECK(std::abs(lapShown - 55) <= 2);

  const double time = race.Clock().Time();
  const std::vector numbers{
      static_cast<int>(time),
      static_cast<int>(time * 100.0) % 100,
  };
  const bool isZero = numbers.back() < 10;
  Overlay overlay = shown.Now();
  CHECK(overlay.lines.size() == 7);
  CHECK(Has(overlay, Text::RESULT_TITLE));
  CHECK(Has(overlay, Text::RESULT_POSITION_VALUE, {race.FinishingPlace()}));
  const auto find = [&](const Overlay& in, bool isNew) {
    const Text usual = isNew ? Text::RESULT_NEW_TIME : Text::RESULT_TIME;
    const Text belowTen =
        isNew ? Text::RESULT_NEW_TIME_ZERO : Text::RESULT_TIME_ZERO;
    const Text key = isZero ? belowTen : usual;
    const std::string text = Texts().Get(key, numbers);
    return std::ranges::count(in.lines, text, &TextLine::text);
  };
  // One lap: the race's time is also the best lap's. Both are new bests.
  CHECK(find(overlay, true) == 2);
  overlay = shown.Now({.raceTime = time, .lap = time + 1.0});
  CHECK(find(overlay, true) == 1);
  CHECK(find(overlay, false) == 1);

  shown.race.Through(ResultStep::FIGURES);
  REQUIRE(race.CurrentResultStep() == ResultStep::REPLAY_QUESTION);
  overlay = shown.Now();
  CHECK(overlay.lines.size() == 3);
  CHECK(Has(overlay, Text::SAVE_QUESTION));
  CHECK(Has(overlay, Text::SAVE_NO));
  shown.race.Through(ResultStep::REPLAY_QUESTION);
  while (race.CurrentResultStep() != ResultStep::NEXT_COURSE) {
    shown.race.Tick();
  }
  overlay = shown.Now();
  REQUIRE(overlay.lines.size() == 1);
  CHECK(Has(overlay, Text::RACE_NEXT_STAGE));
}

TEST_CASE("a failure shows the machines left, the game over its word") {
  Course course = ace::tests::StraightCourse();
  course.laps = 100;
  course.baseTime = 1.0;
  const auto mode = RaceMode::RACING;
  Shown shown(course, {.mode = mode, .retries = 0});
  shown.race.FlyBy();
  shown.race.Through(Phase::RACE);
  shown.race.Tick();
  // The big word alone.
  CHECK(shown.Now().pictures.size() == 1);
  shown.race.Through(EndingStep::WORD);
  CHECK(Count(shown.Now(), Sheet::MACHINES) == 1);
  CHECK(SmallAt(shown.Now(), 370.0f, 380.0f) == 0);
  CHECK(Count(shown.Now(), Sheet::WORDS) == 1);
  shown.race.Through(EndingStep::WAITING);
  CHECK(Count(shown.Now(), Sheet::MACHINES) == 0);
  shown.race.Through(EndingStep::TO_GAME_OVER);
  shown.race.Through(EndingStep::WORD);
  CHECK(Has(shown.Now(), Text::RACE_TRY_AGAIN));
}

TEST_CASE("every page of the menu says what it is for") {
  Menu menu;
  Overlay now = menu.Now();
  CHECK(now.lines.size() == 1);
  CHECK(Has(now, Text::MENU_START));
  CHECK(Count(now, Sheet::NAME) == 1);

  menu.Press(Control::BUTTON);
  now = menu.Now();
  CHECK(Count(now, Sheet::MENU_TITLES) == 1);
  CHECK(now.lines.size() == 2);
  CHECK(Has(now, Text::MENU_MODE_HELP));
  CHECK(Has(now, Text::MENU_MODE_RACING));

  menu.Press(Control::BUTTON);
  menu.Press(Control::RIGHT);
  now = menu.Now();
  CHECK(now.lines.size() == 5);
  CHECK(Has(now, Text::MENU_MACHINE_HELP));
  CHECK(Has(now, Text::MACHINE_2));
  CHECK(Count(now, Sheet::BARS) == 3);

  menu.Press(Control::BUTTON);
  now = menu.Now();
  CHECK(now.lines.size() == 3);
  CHECK(Has(now, Text::MENU_STAGE_HELP));
  CHECK(Has(now, Text::MENU_STAGE_NUMBER, {1}));
  CHECK(Has(now, Text::RANK_NONE));
  menu.Press(Control::RIGHT);
  now = menu.Now();
  CHECK(now.lines.size() == 4);
  CHECK(Has(now, Text::MENU_STAGE_NEEDED, {1}));
}

TEST_CASE("a machine that isn't open says which stage opens it") {
  SaveData save;
  save.bestRanks.at(1) = ace::game::Rank::F;
  Menu menu(save);
  menu.Press(Control::BUTTON);
  menu.Press(Control::BUTTON);
  const auto turnTo = [&menu](int machine) {
    while (menu.Screen().Setup().machine != machine) {
      menu.Press(Control::RIGHT);
    }
    return menu.Now();
  };
  CHECK(turnTo(3).lines.size() == 5);
  Overlay now = turnTo(4);
  CHECK(now.lines.size() == 6);
  CHECK(Has(now, Text::MACHINE_5));
  CHECK(Has(now, Text::MENU_STAGE_NEEDED, {1}));
  // Stage 2 has a rank.
  CHECK(turnTo(5).lines.size() == 5);
  now = turnTo(7);
  CHECK(now.lines.size() == 6);
  CHECK(Has(now, Text::MENU_STAGE_NEEDED, {4}));
}

TEST_CASE("a course without a replay says so, only in Replay") {
  Menu menu;
  menu.Press(Control::BUTTON);
  menu.Press(Control::RIGHT);
  menu.Press(Control::RIGHT);
  CHECK(Has(menu.Now(), Text::MENU_MODE_REPLAY));
  menu.Press(Control::BUTTON);
  // No rank here, and every stage is open.
  CHECK(menu.Now().lines.size() == 2);
  menu.Press(Control::BUTTON);
  CHECK(Has(menu.Now(), Text::RACE_STAGE, {1, 1}));
  CHECK(Has(menu.Now(), Text::MENU_NO_REPLAY));
  menu.Press(Control::RIGHT);
  CHECK(Has(menu.Now(), Text::RACE_STAGE, {1, 2}));
  CHECK(!Has(menu.Now(), Text::MENU_NO_REPLAY));
}

TEST_CASE("the settings show what is set") {
  SaveData save;
  save.options.music = false;
  save.options.graphics = 3;
  save.options.widePicture = false;
  Menu menu(save);
  menu.OpenSettings();
  Overlay now = menu.Now();
  CHECK(now.pictures.empty());
  // The title, the cursor and nine rows.
  CHECK(now.lines.size() == 20);
  CHECK(Has(now, Text::OPTION_SOUND_EFFECTS));
  CHECK(Has(now, Text::OPTION_SCREEN_640));
  const auto rowOf = [&](const std::string& label) {
    return LineOf(menu.Now(), label).value_or(TextLine{}).y;
  };
  const auto valueOf = [&](const std::string& label) {
    const Overlay overlay = menu.Now();
    const auto value =
        std::ranges::find_if(overlay.lines, [&](const TextLine& line) {
          return line.y == rowOf(label) && line.align == Align::RIGHT;
        });
    return value == overlay.lines.end() ? "" : value->text;
  };
  const std::string cursor = Texts().Get(Text::OPTION_CURSOR);
  float last = 0.0f;
  for (const std::string& label : {
           Texts().Get(Text::OPTION_SOUND),
           Texts().Get(Text::OPTION_GRAPHICS),
           Texts().Get(Text::OPTION_SCREEN),
           std::string("Display"),
           std::string("Start Maximized"),
           std::string("Picture"),
           std::string("Smooth Edges"),
           std::string("FPS Counter"),
           std::string("Vibration"),
       }) {
    CAPTURE(label);
    CHECK(rowOf(cursor) == rowOf(label));
    CHECK(rowOf(label) > last);
    last = rowOf(label);
    menu.Press(Control::DOWN);
  }
  // On the board, which ends at 425.
  CHECK(last + 24.0f < 420.0f);

  const std::string off = Texts().Get(Text::OPTION_OFF);
  CHECK(valueOf("Display") == "WINDOW");
  CHECK(valueOf("Start Maximized") == off);
  CHECK(valueOf("Picture") == "4:3");
  CHECK(valueOf("Vibration") == "ON");
  menu.Press(Control::UP);
  menu.Press(Control::RIGHT);
  CHECK(valueOf("Vibration") == off);
  menu.Press(Control::UP);
  CHECK(valueOf("FPS Counter") == off);
  menu.Press(Control::RIGHT);
  CHECK(valueOf("FPS Counter") == "ON");
  menu.Press(Control::UP);
  CHECK(valueOf("Smooth Edges") == "2X");
  menu.Press(Control::RIGHT);
  CHECK(valueOf("Smooth Edges") == "4X");
  menu.Press(Control::RIGHT);
  CHECK(valueOf("Smooth Edges") == off);
  menu.Press(Control::UP);
  menu.Press(Control::RIGHT);
  CHECK(valueOf("Picture") == "WIDE");
  menu.Press(Control::UP);
  menu.Press(Control::RIGHT);
  CHECK(valueOf("Start Maximized") == "ON");
  menu.Press(Control::UP);
  menu.Press(Control::RIGHT);
  CHECK(valueOf("Display") == "FULLSCREEN");
  CHECK(menu.Now().lines.size() == 18);
}

TEST_CASE("the graphics' value names the glow after the original's words") {
  const auto shown = [&](int graphics, bool glow) {
    SaveData save;
    save.options.graphics = graphics;
    save.options.glow = glow;
    Menu menu(save);
    menu.OpenSettings();
    const Overlay now = menu.Now();
    const auto place = std::ranges::find(
        now.lines, Texts().Get(Text::OPTION_GRAPHICS), &TextLine::text);
    REQUIRE(place != now.lines.end());
    return std::next(place)->text;
  };
  CHECK(shown(0, true) == Texts().Get(Text::OPTION_GRAPHICS_ALL) + "&GLOW");
  CHECK(shown(0, false) == Texts().Get(Text::OPTION_GRAPHICS_ALL));
  CHECK(shown(3, true) ==
        Texts().Get(Text::OPTION_GRAPHICS_OBJECTS_LIGHT) + "&GLOW");
  CHECK(shown(7, true) == "GLOW");
  CHECK(shown(7, false) == Texts().Get(Text::OPTION_OFF));
}

TEST_CASE("the resolution is the one the window has") {
  const std::string label = Texts().Get(Text::OPTION_SCREEN);
  const auto shown = [&](const ace::game::Options& options) {
    SaveData save;
    save.options = options;
    Menu menu(save);
    menu.OpenSettings();
    const Overlay now = menu.Now();
    const auto place = std::ranges::find(now.lines, label, &TextLine::text);
    REQUIRE(place != now.lines.end());
    return std::next(place)->text;
  };
  // In the original's words, and as wide as a wide picture.
  CHECK(shown({.chosenScreenSize = 2, .widePicture = false}) ==
        Texts().Get(Text::OPTION_SCREEN_800));
  CHECK(shown({.chosenScreenSize = 2}) == "1067x600");
  // Maximized, or pulled to another size.
  constexpr ace::game::WindowSize OWN{.width = 2560, .height = 1040};
  CHECK(shown({.ownSize = OWN}) == "2560x1040");
  CHECK(shown({.widePicture = false, .ownSize = OWN}) == "2560x1040");
}

TEST_CASE("the course demo shows its credits, its name and where it is") {
  const Course course = ace::tests::WideRing();
  CourseDemoScreen demo(course);
  Controls controls;
  int credits = 0;
  int names = 0;
  bool isOver = false;
  while (!isOver) {
    isOver = demo.Advance(course, controls);
    const Overlay now =
        ace::app::DemoOverlay(demo, {.stage = 1, .course = 2}, Texts(), 1.0f);
    if (const auto credit = demo.CreditShown()) {
      ++credits;
      // Two lines, each on its shadow.
      REQUIRE(now.lines.size() == 4);
      CHECK(now.lines.at(0).text == now.lines.at(2).text);
      CHECK(now.lines.at(0).x == now.lines.at(2).x + 1.0f);
      CHECK(now.lines.at(0).color == ace::render::Color{});
    } else if (demo.ShownPart() == CourseDemoScreen::Part::DRIVE) {
      REQUIRE(now.lines.size() == 2);
      CHECK(Has(now, Text::GAME_NAME));
      CHECK(Has(now, Text::RACE_STAGE, {2, 3}));
    } else {
      CHECK(now.lines.empty());
    }
    names += static_cast<int>(now.pictures.size());
  }
  // 230 of the screen's clock each, and 350 for the name.
  CHECK(std::abs(credits - 4 * 139) <= 4);
  CHECK(std::abs(names - 212) <= 1);
}

TEST_CASE("the course demo's name and course go to a wide picture's sides") {
  const Course course = ace::tests::WideRing();
  CourseDemoScreen demo(course);
  Controls controls;
  const auto now = [&](const PictureFrame& frame) {
    return ace::app::DemoOverlay(demo, {}, Texts(), 1.0f, frame);
  };
  std::vector<std::vector<float>> seen;
  while (!demo.Advance(course, controls)) {
    const std::vector<float> moves = Moves(now({}), now(Wide()));
    if (std::ranges::find(seen, moves) == seen.end()) {
      seen.push_back(moves);
    }
  }
  // The credits and the name over the flight stay where they are.
  for (const std::vector<float>& moves : seen) {
    const bool isDrive = moves == std::vector{-100.0f, 100.0f};
    CHECK((isDrive || std::ranges::count(moves, 0.0f) ==
                          static_cast<std::ptrdiff_t>(moves.size())));
  }
  CHECK(std::ranges::count(seen, std::vector{-100.0f, 100.0f}) == 1);
}

TEST_CASE("the closing shows its cards, which fade, and the stage's rank") {
  ace::game::ClosingScreen closing(ace::game::Rank::C);
  bool hasRank = false;
  std::size_t most = 0;
  for (bool isOver = false; !isOver;) {
    isOver = closing.Advance({});
    const Overlay now = ace::app::ClosingOverlay(closing, Texts());
    const bool hasCard = closing.CardShown().has_value();
    const float brightness =
        closing.CardShown()
            .value_or(ace::game::ClosingScreen::ShownCard{})
            .brightness;
    CHECK(now.lines.empty() == !hasCard);
    most = std::max(most, now.lines.size());
    if (const auto rank = LineOf(now, Texts().Get(Text::RANK_C))) {
      hasRank = true;
      CHECK(rank->color.blue == brightness);
      CHECK(rank->align == Align::CENTER);
      CHECK(now.lines.front().color == rank->color);
    }
  }
  CHECK(hasRank);
  CHECK(most == 3);
}
