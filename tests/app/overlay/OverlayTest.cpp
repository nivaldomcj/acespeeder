#include "MadeTexts.hpp"
#include "app/display/PictureFrame.hpp"
#include "app/overlay/CourseMap.hpp"
#include "app/overlay/Ink.hpp"
#include "app/overlay/Overlay.hpp"
#include "app/overlay/RaceMap.hpp"
#include "game/GamePlayer.hpp"
#include "game/MadeCourse.hpp"
#include "game/MadeRace.hpp"
#include "game/player/Quality.hpp"
#include "render/text/TekturFont.hpp"

#include <catch2/catch_approx.hpp>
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
#include <set>
#include <string>
#include <tuple>
#include <utility>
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
using ace::tests::InkOf;
using ace::tests::Race;
using Catch::Approx;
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

  // Which digit so high stands in the middle of a cell of the original's, on
  // its line.
  std::optional<int> DigitAt(const Overlay& overlay, float middle, float line,
                             float height) {
    const auto found =
        std::ranges::find_if(overlay.lines, [&](const TextLine& digit) {
          const float cell = 2.0f * digit.size;
          return digit.x == Approx(middle) && digit.align == Align::CENTER &&
                 digit.y + cell * ace::render::TEKTUR_LINE == Approx(line) &&
                 cell * ace::render::TEKTUR_CAPITAL == Approx(height);
        });
    if (found == overlay.lines.end()) {
      return std::nullopt;
    }
    CHECK(found->color == ace::app::NUMBERS_COLOR);
    CHECK(!found->isSlanted);
    REQUIRE(found->text.size() == 1);
    return found->text.front() - '0';
  }

  // The original's cells are 32 units wide and high, its digits 25 high.
  std::optional<int> LargeAt(const Overlay& overlay, float x, float y) {
    return DigitAt(overlay, x + 16.0f, y + 29.0f, 25.0f);
  }

  // 20 units, and 16 high.
  std::optional<int> SmallAt(const Overlay& overlay, float x, float y) {
    return DigitAt(overlay, x + 10.0f, y + 18.0f, 16.0f);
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
      SaveData save;
      save.Keep(setup.course, record.raceTime, record.lap);
      return ace::app::RaceOverlay(race.Screen(), race.TheCourse(), setup, save,
                                   Texts(), 1.0f, frame);
    }

    RaceSetup setup;
    Race race;
  };

  // The menu, and what it shows.
  class Menu {
  public:
    explicit Menu(const SaveData& save = {}, bool hasWindow = true)
        : save(save), menu({}, ace::game::STAGES, hasWindow) {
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

    // Then the page behind one of the rows there, counted from 0.
    void OpenSettings(int row) {
      OpenSettings();
      for (int i = 0; i < row; ++i) {
        Press(Control::DOWN);
      }
      Press(Control::BUTTON);
    }

    void NoteDeletion(bool isAll) {
      menu.NoteDeletion(isAll);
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
  for (const char* const label : {"Time", "Pos", "Lap", "Machine"}) {
    CAPTURE(label);
    const TextLine line = LineOf(overlay, label).value_or(TextLine{});
    CHECK(line.text == label);
    CHECK(line.color == ace::render::WHITE);
    CHECK(!line.isSlanted);
  }
  // 4 labels, 5 large and 5 small digits, 2 strokes and the power; no digit
  // twice.
  CHECK(overlay.lines.size() == 17);
  // 2 units of the bar for each point of power.
  const auto bar =
      std::ranges::find(overlay.pictures, Sheet::POWER, &SheetPart::sheet);
  REQUIRE(bar != overlay.pictures.end());
  const float power = shown.race.Screen().PlayersCar().State().power;
  CHECK(bar->from.left == std::trunc(210.0f - 2.0f * power));
  CHECK(bar->from.right - bar->from.left == 200.0f);
  CHECK(overlay.pictures.size() == 1);
}

TEST_CASE("the power bar says how much is left, in percent") {
  using ace::app::PowerText;
  CHECK(PowerText(100.0f) == "100%");
  // 100 only while nothing is lost: a bump costs 0.6.
  CHECK(PowerText(99.9f) == "99%");
  CHECK(PowerText(99.4f) == "99%");
  CHECK(PowerText(50.0f) == "50%");
  CHECK(PowerText(1.6f) == "1%");
  // 0 only when nothing is left.
  CHECK(PowerText(0.3f) == "1%");
  CHECK(PowerText(0.0f) == "0%");
  CHECK(PowerText(-0.5f) == "0%");

  const Course course = ace::tests::StraightCourse();
  const float power = GENERATE(100.0f, 37.0f);
  Shown shown(course, {.power = power});
  shown.race.FlyBy();
  shown.race.Tick();
  const Overlay overlay = shown.Now();
  const auto text =
      LineOf(overlay, power == 100.0f ? "100%" : "37%").value_or(TextLine{});
  // In the middle of the bar, whose place is 420 to 620, 20 to 52.
  const Rectangle ink = ace::tests::InkOf(text);
  CHECK(ink.left + ink.right == Catch::Approx(2.0f * 520.0f));
  CHECK(ink.top + ink.bottom == Catch::Approx(2.0f * 36.0f));
  CHECK(text.color == ace::render::WHITE);
}

TEST_CASE("the letters of the race's display are known before it shows") {
  // Every letter of an overlay with how it is drawn.
  using Look = std::tuple<char, float, float, bool>;
  const auto looksOf = [](const Overlay& overlay) {
    std::set<Look> looks;
    for (const TextLine& line : overlay.lines) {
      for (const char letter : line.text) {
        looks.emplace(letter, line.size, line.stretch, line.isSlanted);
      }
    }
    return looks;
  };
  const std::set<Look> known = looksOf(ace::app::RaceLetters(Texts()));
  const RaceMode mode = GENERATE(RaceMode::RACING, RaceMode::REPLAY);
  Course course = ace::tests::StraightCourse();
  course.laps = 2;
  const RaceSetup setup{.mode = mode, .retries = 3};
  Race race(course, setup, 1, ace::tests::DrivenOn(course, 1));
  race.FlyBy();
  bool hasLapTime = false;
  while (race.Screen().CurrentPhase() == Phase::RACE) {
    REQUIRE(race.Screen().Ticks() < 5000);
    const Overlay now =
        ace::app::RaceOverlay(race.Screen(), course, setup, {}, Texts(), 1.0f);
    CHECK(std::ranges::includes(known, looksOf(now)));
    hasLapTime =
        hasLapTime || std::ranges::any_of(now.lines, [](const TextLine& line) {
          return line.y == 340.0f;
        });
    race.Tick(mode == RaceMode::REPLAY
                  ? ControlSet{}
                  : ace::tests::KeepToSide(race.Screen().PlayersCar().State()));
  }
  CHECK((hasLapTime || mode == RaceMode::REPLAY));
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
  CHECK(std::ranges::count(moves, RIGHT) == 2);
  CHECK(moves.front() == RIGHT);
  CHECK(std::ranges::count(moves, LEFT) == 16);
  CHECK(moves.size() == 18);
}

TEST_CASE("a picked view of the camera is named for a moment") {
  Shown shown(ace::tests::StraightCourse());
  const auto line = [&] {
    std::optional<TextLine> found;
    for (const TextLine& each : shown.Now().lines) {
      if (each.text.starts_with("Camera: ")) {
        CHECK(!found);
        found = each;
      }
    }
    return found;
  };
  CHECK(!line());
  // In the fly-by, below the word Start.
  while (!shown.race.Screen().MessageShown()) {
    REQUIRE(shown.race.Screen().IsFlyingBy());
    shown.race.Tick();
  }
  shown.race.Tick({Control::VIEW_1});
  const TextLine flying = line().value_or(TextLine{});
  CHECK(flying.text == "Camera: NEAR");
  shown.race.FlyBy();
  shown.race.Hold({Control::BUTTON}, 50);
  REQUIRE(shown.race.Screen().CurrentPhase() ==
          ace::game::RaceScreen::Phase::RACE);
  CHECK(!line());
  const std::vector<std::pair<Control, std::string>> views{
      {Control::VIEW_2, "Camera: NORMAL"},
      {Control::VIEW_3, "Camera: FAR"},
      {Control::VIEW_4, "Camera: VERY FAR"},
  };
  const auto known = ace::app::RaceLetters(Texts()).lines;
  for (const auto& [control, text] : views) {
    shown.race.Tick({control});
    const TextLine now = line().value_or(TextLine{});
    CHECK(now.text == text);
    CHECK(now.align == Align::CENTER);
    CHECK(now.x == 320.0f);
    CHECK(now.y < flying.y);
    // Its letters are drawn before the race, not in it.
    CHECK(std::ranges::count(known, text, &TextLine::text) == 1);
    shown.race.Tick();
  }
  // Not over the pause's words.
  shown.race.Press(Control::BACK);
  CHECK(!line());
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
  // The label comes first; the time, the place and the lap go left.
  CHECK((Has(now({}), Text::RACE_REPLAY) || Has(now({}), Text::GAME_NAME)));
  const std::vector<float> moves = Moves(now({}), now(Wide()));
  CHECK(moves.front() == 100.0f);
  CHECK(std::ranges::count(moves, 100.0f) == 1);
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
  // The power, with its number, and the machines left stay.
  CHECK(std::ranges::count(moves, 0.0f) == 4);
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
    const Overlay now = shown.Now({}, frame);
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
    const auto map = RaceMapOf(shown.race.Screen(), RaceMode::RACING,
                               ace::app::CourseMap(shown.race.TheCourse()),
                               1.0f, frame.room);
    CHECK(map.has_value() == isRacing);
    CHECK((!map || isFree(map->place)));
    for (const SheetPart& part : now.pictures) {
      CAPTURE(part.to.left, part.to.top);
      CHECK(isFree(part.to));
      // The map stands beside all of it.
      CHECK((!map || map->place.left >= part.to.right ||
             map->place.top >= part.to.bottom));
    }
    for (const TextLine& line : now.lines) {
      const Rectangle place = InkOf(line);
      CAPTURE(line.text, place.left, place.top);
      CHECK(isFree(place));
      CHECK((!map || map->place.left >= place.right ||
             map->place.top >= place.bottom || map->place.bottom <= place.top));
    }
  };
  check(false);
  shown.race.FlyBy();
  shown.race.Hold({}, 60);
  check(true);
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
  CHECK(!LineOf(practice.Now(), "Machine"));
  CHECK(Count(practice.Now(), Sheet::POWER) == 1);
  CHECK(LineOf(practice.Now(), "100%"));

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
    CHECK(!LineOf(overlay, "100%"));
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
  CHECK(LineOf(shown.Now(), "Machine"));
  CHECK(SmallAt(shown.Now(), 370.0f, 380.0f) == 0);
  CHECK(Count(shown.Now(), Sheet::WORDS) == 1);
  shown.race.Through(EndingStep::WAITING);
  CHECK(!LineOf(shown.Now(), "Machine"));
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

  // The page's name, as large as in the original's picture of it.
  const auto checkTitle = [&now](const std::string& text) {
    CAPTURE(text);
    const TextLine title = LineOf(now, text).value_or(TextLine{});
    CHECK(title.text == text);
    CHECK(!title.isSlanted);
    CHECK(title.color == ace::render::Color{.red = 1.0f, .green = 1.0f});
    const Rectangle ink = InkOf(title);
    CHECK(ink.top == Approx(94.0f));
    CHECK(ink.bottom == Approx(126.0f));
    CHECK((ink.left + ink.right) / 2.0f == Approx(320.0f));
  };
  menu.Press(Control::BUTTON);
  now = menu.Now();
  checkTitle("Mode Select");
  CHECK(now.pictures.empty());
  CHECK(now.lines.size() == 3);
  CHECK(Has(now, Text::MENU_MODE_HELP));
  CHECK(Has(now, Text::MENU_MODE_RACING));

  menu.Press(Control::BUTTON);
  menu.Press(Control::RIGHT);
  now = menu.Now();
  checkTitle("Machine Select");
  CHECK(now.lines.size() == 9);
  CHECK(Has(now, Text::MENU_MACHINE_HELP));
  CHECK(Has(now, Text::MACHINE_2));
  CHECK(Count(now, Sheet::BARS) == 3);

  menu.Press(Control::BUTTON);
  now = menu.Now();
  checkTitle("Stage Select");
  CHECK(now.lines.size() == 4);
  CHECK(Has(now, Text::MENU_STAGE_HELP));
  CHECK(Has(now, Text::MENU_STAGE_NUMBER, {1}));
  CHECK(Has(now, Text::RANK_NONE));
  menu.Press(Control::RIGHT);
  now = menu.Now();
  CHECK(now.lines.size() == 5);
  CHECK(Has(now, Text::MENU_STAGE_NEEDED, {1}));
}

TEST_CASE("a number beside each of a machine's bars says how long it is") {
  Menu menu;
  menu.Press(Control::BUTTON);
  menu.Press(Control::BUTTON);
  // The speed, the steering and the jump of each, in the original's order.
  for (const auto& numbers : std::vector<std::array<std::string, 3>>{
           {"80", "70", "70"},
           {"40", "90", "40"},
           {"60", "60", "80"},
           {"100", "30", "60"},
           {"30", "100", "90"},
           {"70", "80", "30"},
           {"50", "50", "50"},
           {"90", "40", "100"},
       }) {
    CAPTURE(menu.Screen().Setup().machine);
    const Overlay now = menu.Now();
    for (std::size_t row = 0; row < numbers.size(); ++row) {
      const auto text =
          static_cast<Text>(static_cast<int>(Text::MACHINE_SPEED) + row);
      const TextLine label =
          LineOf(now, Texts().Get(text)).value_or(TextLine{});
      const auto number =
          std::ranges::find_if(now.lines, [&](const TextLine& line) {
            return line.y == label.y && line.x > label.x;
          });
      REQUIRE(number != now.lines.end());
      CHECK(number->text == numbers.at(row));
      const auto bar =
          std::ranges::find_if(now.pictures, [&](const SheetPart& part) {
            return part.sheet == Sheet::BARS && part.to.top == label.y;
          });
      REQUIRE(bar != now.pictures.end());
      CHECK(bar->to.right - bar->to.left == std::stof(number->text));
      // In one column, clear of the longest bar, which leans by 5.
      const Rectangle ink = InkOf(*number);
      CHECK(ink.left > 490.0f);
      CHECK(ink.right < 530.0f);
    }
    menu.Press(Control::RIGHT);
  }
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
  CHECK(turnTo(3).lines.size() == 9);
  Overlay now = turnTo(4);
  CHECK(now.lines.size() == 10);
  CHECK(Has(now, Text::MACHINE_5));
  CHECK(Has(now, Text::MENU_STAGE_NEEDED, {1}));
  // Stage 2 has a rank.
  CHECK(turnTo(5).lines.size() == 9);
  now = turnTo(7);
  CHECK(now.lines.size() == 10);
  CHECK(Has(now, Text::MENU_STAGE_NEEDED, {4}));
}

TEST_CASE("a course without a replay says so, only in Replay") {
  Menu menu;
  menu.Press(Control::BUTTON);
  menu.Press(Control::RIGHT);
  menu.Press(Control::RIGHT);
  CHECK(Has(menu.Now(), Text::MENU_MODE_REPLAY));
  menu.Press(Control::BUTTON);
  // The page's name, the stage's and the help: no rank here, and every stage
  // is open.
  CHECK(menu.Now().lines.size() == 3);
  menu.Press(Control::BUTTON);
  CHECK(Has(menu.Now(), Text::RACE_STAGE, {1, 1}));
  CHECK(Has(menu.Now(), Text::MENU_NO_REPLAY));
  menu.Press(Control::RIGHT);
  CHECK(Has(menu.Now(), Text::RACE_STAGE, {1, 2}));
  CHECK(!Has(menu.Now(), Text::MENU_NO_REPLAY));
}

namespace {

  // The rows behind the settings' list, in its order.
  constexpr int GRAPHICS = 0;
  constexpr int SCREEN = 1;
  constexpr int SOUND_AND_CONTROLS = 2;

  using Rows = std::vector<std::pair<std::string, std::string>>;

  // What the settings' page shows, from the top: each row's name and value.
  // The cursor has to go along with the rows.
  Rows RowsOf(Menu& menu) {
    const std::string cursor = Texts().Get(Text::OPTION_CURSOR);
    Rows rows;
    for (const TextLine& line : menu.Now().lines) {
      if (line.align == Align::RIGHT) {
        rows.back().second = line.text;
      } else if (line.align == Align::LEFT && line.text != cursor) {
        rows.emplace_back(line.text, "");
      }
    }
    for (const auto& [name, value] : rows) {
      CAPTURE(name);
      const auto place = LineOf(menu.Now(), name).value_or(TextLine{});
      CHECK(LineOf(menu.Now(), cursor).value_or(TextLine{}).y == place.y);
      menu.Press(Control::DOWN);
    }
    return rows;
  }

}  // namespace

TEST_CASE("the settings' list shows what lies behind it") {
  SaveData save;
  save.options.graphics = PresetOf(ace::game::Quality::ULTRA);
  Menu menu(save);
  menu.OpenSettings();
  CHECK(menu.Now().pictures.empty());
  CHECK(LineOf(menu.Now(), "Settings"));
  CHECK(RowsOf(menu) == Rows{{"Graphics", "ULTRA"},
                             {"Screen", ""},
                             {"Sound and Controls", ""},
                             {"Delete Saved Game", ""}});
}

TEST_CASE("the graphics' page shows how each of them is set") {
  const std::string off = Texts().Get(Text::OPTION_OFF);
  Menu menu;
  menu.OpenSettings(GRAPHICS);
  CHECK(LineOf(menu.Now(), "Graphics"));
  CHECK(!LineOf(menu.Now(), "Settings"));
  CHECK(RowsOf(menu) == Rows{{"Quality", "HIGH"},
                             {"Textures", "ENLARGED"},
                             {"Sky Light", "ON"},
                             {"Reflections", "ON"},
                             {"Shadows", "MACHINES"},
                             {"Speed Effects", "SOFT"},
                             {"Damage Smoke", "ON"},
                             {"Smooth Edges", "2X"},
                             {"Glow", "ON"},
                             {"Sky", "ON"},
                             {"Scenery", "ON"},
                             {"Searchlights", "ON"}});
  // The presets, from the next to the one before.
  const auto quality = [&] { return RowsOf(menu).front().second; };
  for (const std::string preset :
       {"ULTRA", "ORIGINAL", "LOW", "MEDIUM", "HIGH"}) {
    menu.Press(Control::RIGHT);
    CHECK(quality() == preset);
  }
  // All of them changed by hand, from the second on.
  for (int row = 1; row < 12; ++row) {
    menu.Press(Control::DOWN);
    menu.Press(Control::RIGHT);
  }
  menu.Press(Control::DOWN);
  CHECK(RowsOf(menu) == Rows{{"Quality", "CUSTOM"},
                             {"Textures", "ORIGINAL"},
                             {"Sky Light", off},
                             {"Reflections", off},
                             {"Shadows", "EVERYTHING"},
                             {"Speed Effects", "STRONG"},
                             {"Damage Smoke", off},
                             {"Smooth Edges", "4X"},
                             {"Glow", off},
                             {"Sky", off},
                             {"Scenery", off},
                             {"Searchlights", off}});
}

TEST_CASE("each kind of shadows has its name") {
  // The only row that can be SOFT or OFF.
  SaveData save;
  save.options.graphics.speedEffects = ace::game::SpeedEffects::STRONG;
  Menu menu(save);
  menu.OpenSettings(GRAPHICS);
  for (int row = 0; row < 4; ++row) {
    menu.Press(Control::DOWN);
  }
  for (const std::string kind :
       {"EVERYTHING", "OFF", "LEGACY", "SOFT", "MACHINES"}) {
    menu.Press(Control::RIGHT);
    CHECK(LineOf(menu.Now(),
                 kind == "OFF" ? Texts().Get(Text::OPTION_OFF) : kind));
  }
}

TEST_CASE("each step of the speed effects has its name") {
  Menu menu;
  menu.OpenSettings(GRAPHICS);
  for (int row = 0; row < 5; ++row) {
    menu.Press(Control::DOWN);
  }
  for (const std::string step : {"STRONG", "OFF", "SOFT"}) {
    menu.Press(Control::RIGHT);
    CHECK(LineOf(menu.Now(),
                 step == "OFF" ? Texts().Get(Text::OPTION_OFF) : step));
  }
}

TEST_CASE("each view of the camera has its name") {
  Menu menu;
  menu.OpenSettings(SCREEN);
  for (int row = 0; row < 4; ++row) {
    menu.Press(Control::DOWN);
  }
  for (const std::string view : {"FAR", "VERY FAR", "NEAR", "NORMAL"}) {
    menu.Press(Control::RIGHT);
    CHECK(LineOf(menu.Now(), view));
  }
}

TEST_CASE("the screen's page shows how it is set, and less on a phone") {
  const std::string off = Texts().Get(Text::OPTION_OFF);
  SaveData save;
  save.options.widePicture = false;
  Menu menu(save);
  menu.OpenSettings(SCREEN);
  CHECK(LineOf(menu.Now(), "Screen"));
  const std::string resolution = Texts().Get(Text::OPTION_SCREEN);
  CHECK(RowsOf(menu) == Rows{{"Display", "WINDOW"},
                             {resolution, Texts().Get(Text::OPTION_SCREEN_640)},
                             {"Start Maximized", off},
                             {"Picture", "4:3"},
                             {"Camera", "NORMAL"},
                             {"Map", "ON"},
                             {"Skip Intro", off}});
  menu.Press(Control::RIGHT);
  CHECK(RowsOf(menu) == Rows{{"Display", "FULLSCREEN"},
                             {resolution, Texts().Get(Text::OPTION_SCREEN_640)},
                             {"Picture", "4:3"},
                             {"Camera", "NORMAL"},
                             {"Map", "ON"},
                             {"Skip Intro", off}});
  Menu phone({}, false);
  phone.OpenSettings(SCREEN);
  CHECK(RowsOf(phone) == Rows{{"Picture", "WIDE"},
                              {"Camera", "NORMAL"},
                              {"Map", "ON"},
                              {"Skip Intro", off}});
}

TEST_CASE("the sound's page shows how it is set") {
  SaveData save;
  save.options.music = false;
  Menu menu(save);
  menu.OpenSettings(SOUND_AND_CONTROLS);
  CHECK(LineOf(menu.Now(), "Sound and Controls"));
  CHECK(RowsOf(menu) == Rows{{"Music", Texts().Get(Text::OPTION_OFF)},
                             {"Sound Effects", "ON"},
                             {"Vibration", "ON"}});
}

TEST_CASE("the settings stand in the middle of their board") {
  // It sways between 51 and 64 at its top, and 418 and 431 at its foot.
  constexpr float MIDDLE = 241.0f;
  const auto check = [](const Overlay& overlay) {
    float top = 480.0f;
    float bottom = 0.0f;
    for (const TextLine& line : overlay.lines) {
      const Rectangle ink = ace::tests::InkOf(line);
      top = std::min(top, ink.top);
      bottom = std::max(bottom, ink.bottom);
    }
    CAPTURE(top, bottom);
    CHECK(std::abs((top + bottom) / 2.0f - MIDDLE) < 4.0f);
    CHECK(top > 90.0f);
    CHECK(bottom < 392.0f);
  };
  // Each page, in a window, in fullscreen and on a phone, and the question.
  SaveData fullscreen;
  fullscreen.options.fullscreen = true;
  for (const auto& [save, hasWindow] : {
           std::pair(SaveData{}, true),
           std::pair(fullscreen, true),
           std::pair(SaveData{}, false),
       }) {
    for (const int row : {GRAPHICS, SCREEN, SOUND_AND_CONTROLS}) {
      CAPTURE(row);
      Menu menu(save, hasWindow);
      menu.OpenSettings(row);
      check(menu.Now());
    }
    Menu menu(save, hasWindow);
    menu.OpenSettings();
    check(menu.Now());
    menu.Press(Control::UP);
    menu.Press(Control::BUTTON);
    REQUIRE(LineOf(menu.Now(), "Delete Saved Game?"));
    check(menu.Now());
  }
}

TEST_CASE("the question before the saved game is deleted takes the board") {
  Menu menu;
  menu.OpenSettings();
  menu.Press(Control::UP);
  menu.Press(Control::BUTTON);
  const auto isMarked = [&](const char* marked) {
    // The chosen answer blinks.
    int shown = 0;
    for (int tick = 0; tick < 60; ++tick) {
      menu.Wait(1);
      shown += LineOf(menu.Now(), marked) ? 1 : 0;
    }
    return shown > 15 && shown < 45;
  };
  CHECK(isMarked("<<NO>>"));
  CHECK(!isMarked("<<YES>>"));
  const Overlay now = menu.Now();
  CHECK(LineOf(now, "Delete Saved Game?"));
  CHECK(LineOf(now, "will be gone for good, the remix's too."));
  CHECK(LineOf(now, "The settings stay."));
  // The original's answers are about a replay.
  for (const Text other : {
           Text::SAVE_YES,
           Text::SAVE_YES_SELECTED,
           Text::SAVE_NO,
           Text::SAVE_NO_SELECTED,
       }) {
    CHECK(!Has(now, other));
  }
  // No row of the page is left, and all of it is on the board.
  CHECK(!LineOf(now, "Sound and Controls"));
  CHECK(!LineOf(now, Texts().Get(Text::OPTION_CURSOR)));
  for (const TextLine& line : now.lines) {
    CAPTURE(line.text);
    const Rectangle ink = ace::tests::InkOf(line);
    CHECK(ink.left > 120.0f);
    CHECK(ink.right < 520.0f);
    CHECK(ink.top > 110.0f);
    CHECK(ink.bottom < 420.0f);
  }
  menu.Press(Control::LEFT);
  CHECK(isMarked("<<YES>>"));
  CHECK(!isMarked("<<NO>>"));
  menu.Press(Control::BUTTON);
  // The page is back, and says that it is done.
  CHECK(LineOf(menu.Now(), "Sound and Controls"));
  CHECK(LineOf(menu.Now(), "Delete Saved Game"));
  CHECK(LineOf(menu.Now(), "DONE"));
  menu.NoteDeletion(false);
  CHECK(LineOf(menu.Now(), "NOT ALL"));
  CHECK(!LineOf(menu.Now(), "DONE"));
}

TEST_CASE("the settings are called Settings, in the modes and on their page") {
  Menu menu;
  menu.Press(Control::BUTTON);
  for (int i = 0; i < static_cast<int>(Choice::SETTINGS); ++i) {
    menu.Press(Control::RIGHT);
  }
  CHECK(LineOf(menu.Now(), "Settings"));
  CHECK(!Has(menu.Now(), Text::MENU_MODE_SETTING));
  menu.Press(Control::BUTTON);
  CHECK(LineOf(menu.Now(), "Settings"));
  CHECK(!Has(menu.Now(), Text::OPTION_TITLE));
}

TEST_CASE("the resolution is the one the window has") {
  const std::string label = Texts().Get(Text::OPTION_SCREEN);
  const auto shown = [&](const ace::game::Options& options) {
    SaveData save;
    save.options = options;
    Menu menu(save);
    menu.OpenSettings(SCREEN);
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
      // Two lines. The original's shadow is gone: all words have an edge.
      REQUIRE(now.lines.size() == 2);
      CHECK(now.lines.at(0).color == ace::render::WHITE);
      CHECK(now.lines.at(1).y == now.lines.at(0).y + 30.0f);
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
