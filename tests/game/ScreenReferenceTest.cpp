// The menu, the opening, the course demo and the closing next to the
// original's own, from its code in an emulator (analysis/phase2/tracer/
// screens.py writes the files and says how). What they decide is the same
// tick for tick; where their models and cameras are only shows, so being very
// close is enough.
#include "PlayerCourses.hpp"
#include "game/OriginalCars.hpp"
#include "game/course/Road.hpp"
#include "game/screens/ClosingScreen.hpp"
#include "game/screens/CourseDemoScreen.hpp"
#include "game/screens/MenuScreen.hpp"
#include "game/screens/OpeningScreen.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <vector>

using ace::game::ClosingScreen;
using ace::game::Control;
using ace::game::Controls;
using ace::game::ControlSet;
using ace::game::Course;
using ace::game::CourseDemoScreen;
using ace::game::CourseSet;
using ace::game::Doors;
using ace::game::MenuScreen;
using ace::game::OpeningScreen;
using ace::game::Prop;
using ace::game::PropKind;
using ace::game::Props;
using ace::game::RaceMode;
using ace::game::RaceSetup;
using ace::game::Rank;
using ace::game::SaveData;
using ace::game::Sound;
using ace::math::Pose;
using ace::math::Vector3;
using ace::tests::OriginalFile;

namespace {

  // Units of the world, and of a direction one unit long.
  constexpr float NEAR_PLACE = 0.05f;
  constexpr float NEAR_LOOK = 0.0005f;

  // Doors this far apart are out of sight.
  constexpr float OPEN_DOORS = 78.0f;

  Vector3 ReadVector(OriginalFile& file) {
    const float x = file.Float();
    const float y = file.Float();
    const float z = file.Float();
    return {.x = x, .y = y, .z = z};
  }

  // Where something stands, and its own forward and up.
  struct Stand {
    Vector3 place;
    Vector3 forward;
    Vector3 up;
  };

  Stand ReadStand(OriginalFile& file) {
    const Vector3 place = ReadVector(file);
    const Vector3 forward = ReadVector(file);
    return {.place = place, .forward = forward, .up = ReadVector(file)};
  }

  // The original adds the menu's clock up in single precision: after a
  // minute, what spins by it has turned a hair more or less than ours.
  constexpr float NEAR_SPIN = 0.005f;

  bool IsNear(const Pose& ours, const Stand& theirs,
              float nearPlace = NEAR_PLACE, float nearLook = NEAR_LOOK) {
    return Length(ours.position - theirs.place) < nearPlace &&
           Length(ours.orientation.forward - theirs.forward) < nearLook &&
           Length(ours.orientation.up - theirs.up) < nearLook;
  }

  // The models by the numbers screens.py gives them.
  constexpr int TUNNEL = 13;
  constexpr int DOOR = 14;
  constexpr int MANY = 16;
  int NumberOf(const Prop& prop) {
    constexpr std::array KINDS{
        PropKind::TITLE,          PropKind::BACKGROUND,
        PropKind::DISC,           PropKind::SETTINGS_BOARD,
        PropKind::MODE_BOX,       PropKind::MACHINE,
        PropKind::STAGE_BOARD,    PropKind::COURSE_BOARD,
        PropKind::LETTER_T,       PropKind::LETTER_N,
        PropKind::OPENING_GROUND, PropKind::PRODUCTION,
        PropKind::START_SIGN,     PropKind::TUNNEL,
    };
    // The closing's wheel has the title's place in the original's memory.
    const PropKind kind =
        prop.kind == PropKind::ROLL ? PropKind::TITLE : prop.kind;
    const auto at = std::ranges::find(KINDS, kind) - KINDS.begin();
    return static_cast<int>(at) * MANY + prop.number;
  }

  using Models = std::map<int, Stand>;

  Models ReadModels(OriginalFile& file) {
    Models models;
    const int count = file.Int();
    for (int i = 0; i < count; ++i) {
      const int number = file.Int();
      models.emplace(number, ReadStand(file));
    }
    return models;
  }

  // Finds the models that only one of the two shows, or that stand somewhere
  // else.
  std::set<int> Differences(const Models& theirs, const Props& props,
                            const Doors& doors, float nearLook = NEAR_LOOK) {
    std::map<int, Pose> ours;
    for (const Prop& prop : props.Now()) {
      ours.emplace(NumberOf(prop), prop.pose);
    }
    if (doors.AreShown()) {
      const auto halves = doors.At(1.0f, {});
      ours.emplace(DOOR * MANY, halves.front());
      ours.emplace(DOOR * MANY + 1, halves.back());
    }
    std::set<int> different;
    for (const auto& [number, stand] : theirs) {
      const auto own = ours.find(number);
      const bool isOpenDoor =
          number >= DOOR * MANY && std::abs(stand.place.y) > OPEN_DOORS;
      // The original moves the tunnel in whole units.
      const float nearPlace = number == TUNNEL * MANY ? 1.01f : NEAR_PLACE;
      if (own == ours.end()
              ? !isOpenDoor
              : !IsNear(own->second, stand, nearPlace, nearLook)) {
        different.insert(number);
      }
    }
    for (const auto& [number, pose] : ours) {
      if (!theirs.contains(number)) {
        different.insert(number);
      }
    }
    return different;
  }

  ControlSet Held(unsigned bits) {
    ControlSet held;
    for (unsigned i = 0; i < static_cast<unsigned>(Control::COUNT); ++i) {
      if ((bits >> i) % 2U == 1U) {
        held.Add(static_cast<Control>(i));
      }
    }
    return held;
  }

  // The menu's pages by the original's numbers.
  MenuScreen::Page PageOf(int number) {
    using Page = MenuScreen::Page;
    static const std::map<int, Page> PAGES{
        {200, Page::INTRO},    {300, Page::TITLE},      {400, Page::MODES},
        {500, Page::MACHINES}, {600, Page::STAGES},     {700, Page::COURSES},
        {800, Page::TO_RACE},  {900, Page::TO_ATTRACT}, {1000, Page::SETTINGS},
        {1200, Page::TO_EXIT},
    };
    return PAGES.at(number);
  }

  // One tick of the original's menu.
  struct MenuTick {
    int keys = 0;
    // The page the player is on, and for how long.
    int page = 0;
    int pageTicks = 0;
    // Whether a page came in this tick, so that its models are not there yet,
    // or went, which may be the one that is back already.
    bool isTurning = false;
    std::array<int, 4> choices{};
    int row = 0;
    std::array<int, 4> options{};
    int sounds = 0;
    bool isSaved = false;
    // The state the game goes to, or 0.
    int next = 0;
    Models models;
  };

  MenuTick ReadMenuTick(OriginalFile& file) {
    MenuTick tick;
    tick.keys = file.Int();
    for (int i = 0; i < 3; ++i) {
      const int page = file.Int();
      const int state = file.Int();
      const int ticks = file.Int();
      if (state == 300) {
        tick.page = page;
        tick.pageTicks = ticks;
        tick.isTurning = tick.isTurning || ticks == 0;
      }
      if (page == 100 && ticks == 1) {
        tick.isTurning = true;
      }
    }
    for (int& choice : tick.choices) {
      choice = file.Int();
    }
    tick.row = file.Int();
    for (int& option : tick.options) {
      option = file.Int();
    }
    tick.sounds = file.Int();
    tick.isSaved = file.Int() != 0;
    tick.next = file.Int();
    tick.models = ReadModels(file);
    return tick;
  }

  // The original numbers its sounds 4, 5 and 7; the file has a bit for each.
  std::uint32_t SoundBit(std::optional<Sound> sound) {
    return sound ? 1U << (static_cast<std::uint32_t>(*sound) + 1U) : 0U;
  }

  // Its settings page has three rows and ours some more. From the first time
  // a walk goes over the edge of its three to when it leaves the page, the
  // two are on different rows and change different options.
  class SettingRows {
  public:
    void Check(const MenuTick& tick, const MenuScreen& menu, SaveData& save) {
      isApart =
          isApart || menu.ChosenRow() > MenuScreen::SettingRow::SCREEN_SIZE;
      if (isApart && menu.CurrentPage() != MenuScreen::Page::SETTINGS) {
        isApart = false;
        save.options.music = tick.options.at(1) != 0;
        save.options.soundEffects = tick.options.at(2) != 0;
        save.options.chosenScreenSize = tick.options.at(3);
      }
      CheckGraphics(tick, menu, save.options);
      if (isApart) {
        return;
      }
      REQUIRE(tick.row == static_cast<int>(menu.ChosenRow()));
      REQUIRE(tick.options ==
              std::array{tick.options.at(0),
                         static_cast<int>(save.options.music),
                         static_cast<int>(save.options.soundEffects),
                         save.options.chosenScreenSize});
      ticksTogether += menu.CurrentPage() == MenuScreen::Page::SETTINGS ? 1 : 0;
    }

    // On the page.
    [[nodiscard]] int TicksTogether() const {
      return ticksTogether;
    }

  private:
    // Ours has each of the original's eight values twice, with the glow and
    // without: a press goes half as far.
    void CheckGraphics(const MenuTick& tick, const MenuScreen& menu,
                       ace::game::Options& options) {
      const int its = tick.options.at(0);
      if (menu.CurrentPage() != MenuScreen::Page::SETTINGS) {
        options.graphics = its;
        options.glow = true;
        atOpening = its;
        return;
      }
      if (isApart) {
        return;
      }
      const int ours = 2 * options.graphics + (options.glow ? 0 : 1);
      REQUIRE(ours % 8 == (atOpening + its) % 8);
    }

    int atOpening = 0;
    bool isApart = false;
    int ticksTogether = 0;
  };

  void CheckChoices(const MenuTick& tick, const MenuScreen& menu) {
    const RaceSetup setup = menu.Setup();
    REQUIRE(menu.CurrentPage() == PageOf(tick.page));
    REQUIRE(menu.PageTicks() == tick.pageTicks);
    REQUIRE(tick.choices == std::array{static_cast<int>(menu.Chosen()),
                                       setup.machine, setup.course.stage,
                                       setup.course.course});
    const std::uint32_t ours = SoundBit(menu.SoundStarted());
    const auto its = static_cast<std::uint32_t>(tick.sounds);
    // Ours has a last row that left and right don't change.
    const bool isOnOurLast =
        menu.CurrentPage() == MenuScreen::Page::SETTINGS &&
        menu.ChosenRow() == MenuScreen::SettingRow::DELETE_SAVE;
    const ControlSet held = Held(static_cast<unsigned>(tick.keys));
    const bool isChange = held.Has(Control::LEFT) || held.Has(Control::RIGHT);
    if (isOnOurLast && isChange && its == SoundBit(Sound::CURSOR)) {
      REQUIRE(ours == 0U);
    } else {
      REQUIRE(ours == its);
    }
  }

}  // namespace

namespace {

  // The original leaves its settings with the button as well; ours changes a
  // row with it, so there it goes back instead, for as long as it is held.
  class ButtonOfSettings {
  public:
    ControlSet InOurs(ControlSet held, bool isInSettings) {
      const bool isDown = held.Has(Control::BUTTON);
      if (isDown && !wasDown) {
        isBack = isInSettings;
      }
      wasDown = isDown;
      if (isDown && isBack) {
        held.Set(Control::BUTTON, false);
        held.Add(Control::BACK);
      }
      return held;
    }

  private:
    bool wasDown = false;
    bool isBack = false;
  };

}  // namespace

TEST_CASE("the menu goes as the original's, whatever is pressed") {
  OriginalFile file("menu.bin", "phase2/screens");
  std::set<MenuScreen::Event> ends;
  SettingRows rows;
  int walks = 0;
  for (; !file.IsAtEnd(); ++walks) {
    CourseSet replays(static_cast<std::uint64_t>(file.Int()));
    replays |= CourseSet(static_cast<std::uint64_t>(file.Int())) << 18U;
    SaveData save;
    for (int stage = 0; stage < ace::game::STAGES; ++stage) {
      save.bestRanks.at(static_cast<std::size_t>(stage)) =
          static_cast<Rank>(file.Int());
    }
    save.options.graphics = file.Int();
    save.options.music = file.Int() != 0;
    save.options.soundEffects = file.Int() != 0;
    save.options.screenSize = file.Int();
    save.options.chosenScreenSize = file.Int();
    const int ticks = file.Int();
    MenuScreen menu;
    Controls controls;
    ButtonOfSettings button;
    for (int i = 0; i < ticks; ++i) {
      INFO("walk " << walks << ", tick " << i);
      const MenuTick tick = ReadMenuTick(file);
      controls.Advance(
          button.InOurs(Held(static_cast<unsigned>(tick.keys)),
                        menu.CurrentPage() == MenuScreen::Page::SETTINGS));
      // The original's machines are all open: so are ours, on their page.
      const auto ranks = save.bestRanks;
      if (menu.CurrentPage() == MenuScreen::Page::MACHINES) {
        save.bestRanks.fill(Rank::F);
      }
      const auto event = menu.Advance(controls, replays, save);
      save.bestRanks = ranks;
      REQUIRE((event == MenuScreen::Event::SETTINGS_KEPT) ==
              (tick.isSaved && tick.next == 0));
      if (tick.next != 0) {
        const auto end = event.value_or(MenuScreen::Event::SETTINGS_KEPT);
        ends.insert(end);
        REQUIRE((end == MenuScreen::Event::EXIT) == (tick.next == 800));
        // The attract mode has gone on to pick its course.
        if (end == MenuScreen::Event::RACE) {
          REQUIRE(tick.next == 500);
          REQUIRE(menu.Setup().mode ==
                  static_cast<RaceMode>(tick.choices.front()));
        }
        break;
      }
      CheckChoices(tick, menu);
      rows.Check(tick, menu, save);
      const std::set<int> different =
          Differences(tick.models, menu.Models(), menu.DoorsAhead(), NEAR_SPIN);
      CAPTURE(different, tick.page, tick.pageTicks);
      // The original draws each model once as the menu opens.
      REQUIRE((different.empty() || tick.isTurning || i == 0));
    }
  }
  CHECK(walks == 48);
  // Of the 1,547 ticks its page is open.
  CHECK(rows.TicksTogether() == 1279);
  CHECK(ends == std::set{MenuScreen::Event::RACE, MenuScreen::Event::ATTRACT,
                         MenuScreen::Event::EXIT});
}

TEST_CASE("the opening goes as the original's") {
  // Where the original's camera is for one tick, between two parts, is a
  // slip.
  constexpr int SLIP = 1170;
  OriginalFile file("opening.bin", "phase2/screens");
  const int ticks = file.Int();
  OpeningScreen opening;
  Controls controls;
  for (int tick = 0; tick < ticks; ++tick) {
    INFO("tick " << tick);
    const bool isOver = opening.Advance(controls);
    REQUIRE(isOver == (tick == ticks - 1));
    const Stand camera = ReadStand(file);
    const Vector3 light = ReadVector(file);
    static_cast<void>(file.Int());
    static_cast<void>(file.Float());
    static_cast<void>(file.Int());
    const Models models = ReadModels(file);
    // The original draws each model once as it starts.
    if (tick == SLIP || tick == 0) {
      continue;
    }
    REQUIRE(IsNear(opening.Camera().Now(), camera));
    REQUIRE(Length(opening.Light() - light) < 0.002f);
    REQUIRE(
        Differences(models, opening.Models(), opening.DoorsAhead()).empty());
  }
}

TEST_CASE("the closing goes as the original's") {
  OriginalFile file("closing.bin", "phase2/screens");
  const int ticks = file.Int();
  ClosingScreen closing(Rank::C);
  for (int tick = 0; tick < ticks; ++tick) {
    INFO("tick " << tick);
    REQUIRE(closing.Advance({}) == (tick == ticks - 1));
    REQUIRE(IsNear(ClosingScreen::Camera(), ReadStand(file)));
    REQUIRE(Length(ClosingScreen::Light() - ReadVector(file)) < NEAR_LOOK);
    REQUIRE(closing.SoundsRank() == (file.Int() == 2));
    const float brightness = file.Float();
    const int card = file.Int();
    const auto shown = closing.CardShown();
    REQUIRE((shown ? static_cast<int>(shown->card) : -1) == card);
    REQUIRE(std::abs((shown ? shown->brightness : 0.0f) - brightness) < 0.001f);
    REQUIRE(
        Differences(ReadModels(file), closing.Models(), closing.DoorsAhead())
            .empty());
  }
}

TEST_CASE("the course demo goes as the original's") {
  OriginalFile file("demo.bin", "phase2/screens");
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  const std::map<int, CourseDemoScreen::Part> parts{
      {10, CourseDemoScreen::Part::FLIGHT},
      {20, CourseDemoScreen::Part::DRIVE},
      {30, CourseDemoScreen::Part::SIGN},
      {40, CourseDemoScreen::Part::TUNNEL},
      {50, CourseDemoScreen::Part::CLOSING},
  };
  std::set<CourseDemoScreen::Part> seen;
  int runs = 0;
  for (; !file.IsAtEnd(); ++runs) {
    const int number = file.Int();
    const int press = file.Int();
    const int viewPress = file.Int();
    const int ticks = file.Int();
    const Course& course = courses.at(static_cast<std::size_t>(number));
    const Pose sign = file.ReadPose();
    REQUIRE(Length(PlaceOfStartSign(course).position - sign.position) <
            NEAR_PLACE);
    CourseDemoScreen demo(course);
    Controls controls;
    int lastPart = 10;
    bool leftFlight = false;
    for (int tick = 0; tick < ticks; ++tick) {
      INFO("course " << number << ", tick " << tick);
      ControlSet held;
      if (tick == press) {
        held.Add(Control::BUTTON);
      }
      if (tick == viewPress) {
        held.Add(Control::VIEW_4);
      }
      controls.Advance(held);
      REQUIRE(demo.Advance(course, controls) == (tick == ticks - 1));
      const int part = file.Int();
      const Pose camera = file.ReadPose();
      const int credit = file.Int();
      Models models = ReadModels(file);
      REQUIRE(demo.CurrentPart() == parts.at(part));
      seen.insert(demo.CurrentPart());
      const auto shown = demo.CreditShown();
      REQUIRE((shown ? static_cast<int>(*shown) + 1 : 0) == credit);
      // In the tick a part begins the original's camera may be anywhere, and
      // after a flight cut short it goes on from where the last race left
      // it.
      leftFlight = leftFlight || (lastPart == 10 && part == 50);
      if (part == lastPart && tick > 0) {
        REQUIRE((leftFlight || IsNear(demo.Camera().Now(),
                                      {.place = camera.position,
                                       .forward = camera.orientation.forward,
                                       .up = camera.orientation.up})));
        // Until it turns, the sign belongs to the course.
        if (part == 20 || (part == 50 && demo.Models().Now().empty())) {
          models.erase(12 * MANY);
        }
        REQUIRE(Differences(models, demo.Models(), demo.DoorsAhead()).empty());
      }
      lastPart = part;
    }
  }
  CHECK(runs == 7);
  CHECK(seen.size() == 5);
}
