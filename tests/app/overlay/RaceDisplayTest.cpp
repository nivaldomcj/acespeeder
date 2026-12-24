#include "MadeTexts.hpp"
#include "app/display/PictureFrame.hpp"
#include "app/overlay/CourseMap.hpp"
#include "app/overlay/GlowingWords.hpp"
#include "app/overlay/Ink.hpp"
#include "app/overlay/Overlay.hpp"
#include "app/overlay/RaceMap.hpp"
#include "game/GamePlayer.hpp"
#include "game/MadeCourse.hpp"
#include "game/MadeRace.hpp"
#include "platform/input/TouchLayout.hpp"
#include "platform/input/Touches.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_all.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Where the parts of the race's display stand in windows of every size.

using ace::app::CourseMap;
using ace::app::Overlay;
using ace::app::PictureFrame;
using ace::app::RaceMap;
using ace::assets::GameText;
using ace::assets::Text;
using ace::game::Control;
using ace::game::ControlSet;
using ace::game::Course;
using ace::game::RaceMode;
using ace::game::RaceSetup;
using ace::game::SaveData;
using ace::platform::Touches;
using ace::platform::WindowShape;
using ace::render::Rectangle;
using ace::render::TextLine;
using ace::tests::InkOf;
using ace::tests::Race;
using Phase = ace::game::RaceScreen::Phase;

namespace {

  // Texts of our own, as long as the game's.
  const GameText& Texts() {
    static const GameText TEXTS = [] {
      std::array<std::string, ace::assets::TEXT_COUNT> words =
          ace::tests::MadeTexts();
      const auto put = [&](Text key, const std::string& text) {
        words.at(static_cast<std::size_t>(key)) = text;
      };
      put(Text::RACE_STAGE, "Stage %d-%d");
      put(Text::RACE_LAP_TIME, "Lap %d\"%2d");
      put(Text::RACE_LAP_TIME_ZERO, "Lap %d\"0%d");
      put(Text::RACE_BEST_TIME, "Best Time %d\"%2d");
      put(Text::RACE_BEST_LAP, "Best Lap %d\"%2d");
      put(Text::RACE_REPLAY, "REPLAY");
      put(Text::GAME_NAME, "AceSpeeder!");
      put(Text::PAUSE_TITLE, "PAUSE");
      put(Text::PAUSE_CONTINUE_GAME, "Continue Game");
      put(Text::PAUSE_CONTINUE_GAME_SELECTED, "<<Continue Game>>");
      // Longer than it is without its marks.
      put(Text::PAUSE_RETURN, "<<Return Menu>>");
      return GameText(words);
    }();
    return TEXTS;
  }

  Course TwoLaps() {
    Course course = ace::tests::StraightCourse();
    course.laps = 2;
    return course;
  }

  enum class Moment : std::uint8_t { FLY_BY, SECOND_LAP, REPLAY, PAUSE };

  struct Part {
    std::string name;
    Rectangle place;
  };

  // A race at one moment, and all that is shown over it in a window.
  class Display {
  public:
    explicit Display(Moment moment) : moment(moment), race(TwoLaps(), setup) {
      if (moment == Moment::FLY_BY) {
        race.Tick();
        return;
      }
      if (moment == Moment::REPLAY) {
        setup.mode = RaceMode::REPLAY;
        race = Race(TwoLaps(), setup, 1, ace::tests::DrivenOn(TwoLaps()));
      }
      // The time of the first lap shows for a while.
      ToSecondLap();
      if (moment == Moment::PAUSE) {
        race.Press(Control::BACK);
        REQUIRE(race.Screen().CurrentPhase() == Phase::PAUSE);
      }
    }

    // As the app has it: the buttons go away in the pause, and the map stays
    // where it stood beside them. A replay has none.
    [[nodiscard]] PictureFrame FrameFor(const WindowShape& window,
                                        bool isWide) const {
      return FrameWith(window, isWide, moment != Moment::PAUSE);
    }

    [[nodiscard]] std::optional<RaceMap> MapIn(const WindowShape& window,
                                               bool isWide) const {
      return RaceMapOf(race.Screen(), setup.mode, map, 1.0f,
                       FrameWith(window, isWide, true).room);
    }

    [[nodiscard]] Overlay OverlayIn(const PictureFrame& frame,
                                    bool showsMap = true) const {
      SaveData save;
      save.options.showsMap = showsMap;
      return ace::app::RaceOverlay(race.Screen(), race.TheCourse(), setup, save,
                                   Texts(), 1.0f, frame);
    }

    [[nodiscard]] std::vector<Part> PartsIn(const WindowShape& window,
                                            bool isWide) const {
      const PictureFrame frame = FrameFor(window, isWide);
      const Overlay now = OverlayIn(frame);
      std::vector<Part> parts;
      parts.reserve(now.lines.size() + now.pictures.size() + 1);
      for (const TextLine& line : now.lines) {
        parts.push_back({.name = line.text, .place = InkOf(line)});
      }
      for (const auto& picture : now.pictures) {
        parts.push_back({.name = "power", .place = picture.to});
      }
      if (const auto shown = MapIn(window, isWide)) {
        parts.push_back({.name = "map", .place = shown->place});
      }
      if (moment == Moment::FLY_BY) {
        // At rest, where it can be read. It comes a little later.
        const ace::game::RaceScreen::Message start{
            .word = ace::game::RaceScreen::Word::START,
            .progress = 1.0f,
        };
        parts.push_back({
            .name = "Start",
            .place = ace::app::BigWord(start, frame.margin).to,
        });
      }
      return parts;
    }

  private:
    void ToSecondLap() {
      race.FlyBy();
      ace::tests::SideLane lane;
      while (race.Screen().PlayersCar().State().lap < 2) {
        REQUIRE(race.Screen().Ticks() < 5000);
        // The button would pause a replay.
        race.Tick(moment == Moment::REPLAY
                      ? ControlSet{}
                      : lane.Next(race.Screen().PlayersCar().State()));
      }
    }

    [[nodiscard]] PictureFrame FrameWith(const WindowShape& window, bool isWide,
                                         bool hasButtons) const {
      const auto width = static_cast<std::uint32_t>(window.width);
      const auto height = static_cast<std::uint32_t>(window.height);
      Touches touches(true);
      touches.SetWindow(window, ace::app::PictureAspect(isWide, width, height));
      touches.SetUse({
          .isDriving = hasButtons && moment != Moment::REPLAY,
          .canPause = moment != Moment::FLY_BY,
      });
      return ace::app::FrameIn(isWide, width, height, window,
                               touches.ShownButtons());
    }

    Moment moment;
    RaceSetup setup{.retries = 3};
    Race race;
    CourseMap map{TwoLaps()};
  };

  bool Overlap(const Rectangle& one, const Rectangle& other) {
    // Less than that is no matter.
    constexpr float SLACK = 0.5f;
    return one.left < other.right - SLACK && one.right > other.left + SLACK &&
           one.top < other.bottom - SLACK && one.bottom > other.top + SLACK;
  }

  bool IsInPicture(const Rectangle& place, float margin) {
    return place.top >= 0.0f && place.bottom <= ace::render::SCREEN_HEIGHT &&
           place.left >= -margin &&
           place.right <= ace::render::SCREEN_WIDTH + margin;
  }

  bool IsWithin(const Rectangle& one, const Rectangle& other) {
    return one.left >= other.left && one.right <= other.right &&
           one.top >= other.top && one.bottom <= other.bottom;
  }

  // The number that belongs on the power's bar.
  bool IsOnItsBar(const Part& one, const Part& other) {
    return one.name.ends_with('%') && other.name == "power" &&
           IsWithin(one.place, other.place);
  }

  // What is wrong with these parts, in words.
  std::string WrongWith(const std::vector<Part>& parts,
                        const PictureFrame& frame) {
    std::string wrong;
    for (std::size_t i = 0; i < parts.size(); ++i) {
      const Part& part = parts.at(i);
      if (part.name != "Start" && !frame.room.IsFree(part.place)) {
        wrong += part.name + " under a button; ";
      }
      if (!IsInPicture(part.place, frame.margin)) {
        wrong += part.name + " out of the picture; ";
      }
      for (std::size_t j = i + 1; j < parts.size(); ++j) {
        if (Overlap(part.place, parts.at(j).place) &&
            !IsOnItsBar(part, parts.at(j))) {
          wrong += part.name + " over " + parts.at(j).name + "; ";
        }
      }
    }
    return wrong;
  }

  // From less than half of a small phone's screen to a tablet's whole one,
  // with nothing hidden at the sides or as much as on any phone.
  std::vector<WindowShape> Windows() {
    constexpr int SMALLEST = 280;
    constexpr int WIDEST = 1400;
    constexpr int HIGHEST = 1000;
    constexpr int STEP = 30;
    constexpr float HIDDEN = 62.0f;
    constexpr int NARROWEST_HIDDEN = 360;
    std::vector<WindowShape> windows;
    for (int width = SMALLEST; width <= WIDEST; width += STEP) {
      for (int height = SMALLEST; height <= HIGHEST; height += STEP) {
        WindowShape window{
            .width = static_cast<float>(width),
            .height = static_cast<float>(height),
        };
        windows.push_back(window);
        // Where a phone hides something, not even half of it is narrower.
        if (width < NARROWEST_HIDDEN) {
          continue;
        }
        window.bottom = 21.0f;
        window.left = HIDDEN;
        windows.push_back(window);
        window.right = HIDDEN;
        windows.push_back(window);
        window.left = 0.0f;
        windows.push_back(window);
      }
    }
    return windows;
  }

  constexpr std::array WHOLE_SCREENS{
      // Phones, new and old, and tablets.
      WindowShape{
          .width = 932,
          .height = 430,
          .left = 59,
          .right = 59,
          .bottom = 21,
      },
      WindowShape{
          .width = 874,
          .height = 402,
          .left = 62,
          .right = 62,
          .bottom = 21,
      },
      WindowShape{.width = 915, .height = 412, .left = 40, .bottom = 24},
      WindowShape{.width = 667, .height = 375},
      WindowShape{.width = 640, .height = 360},
      WindowShape{.width = 1210, .height = 834, .top = 32, .bottom = 20},
      WindowShape{.width = 1024, .height = 768, .top = 24},
      WindowShape{.width = 960, .height = 600, .top = 24},
  };

}  // namespace

TEST_CASE("in any window the race's display is clear of the touch buttons") {
  const Moment moment = GENERATE(Moment::FLY_BY, Moment::SECOND_LAP,
                                 Moment::REPLAY, Moment::PAUSE);
  const Display display(moment);
  const std::size_t all =
      display.PartsIn({.width = 640, .height = 480}, false).size();
  for (const WindowShape& window : Windows()) {
    for (const bool isWide : {false, true}) {
      const std::vector<Part> parts = display.PartsIn(window, isWide);
      const std::string wrong =
          WrongWith(parts, display.FrameFor(window, isWide));
      if (parts.size() != all || !wrong.empty()) {
        CAPTURE(static_cast<int>(moment), window.width, window.height,
                window.left, window.right, isWide);
        CHECK(parts.size() == all);
        CHECK(wrong == "");
      }
    }
  }
}

TEST_CASE("on a whole screen nothing of the race's display goes up") {
  const Moment moment = GENERATE(Moment::FLY_BY, Moment::SECOND_LAP,
                                 Moment::REPLAY, Moment::PAUSE);
  const WindowShape& window = GENERATE(from_range(WHOLE_SCREENS));
  const bool isWide = GENERATE(false, true);
  CAPTURE(static_cast<int>(moment), window.width, window.height, isWide);
  const Display display(moment);
  const Overlay usual = display.OverlayIn({});
  const Overlay now = display.OverlayIn(display.FrameFor(window, isWide));
  REQUIRE(now.lines.size() == usual.lines.size());
  for (std::size_t i = 0; i < now.lines.size(); ++i) {
    CAPTURE(now.lines.at(i).text);
    CHECK(now.lines.at(i).y == usual.lines.at(i).y);
  }
  if (const auto map = display.MapIn(window, isWide)) {
    CHECK(map->place.bottom == ace::app::MapPlace(moment == Moment::REPLAY
                                                      ? RaceMode::REPLAY
                                                      : RaceMode::RACING)
                                   .bottom);
  }
}

TEST_CASE("the lap's time makes way for the map only where it shows") {
  const Display display(Moment::REPLAY);
  // The map is under the time in a replay in half of a phone's screen whose
  // right side is hidden.
  const PictureFrame frame = display.FrameFor(
      {.width = 437, .height = 402, .right = 62, .bottom = 21}, true);
  const auto heightOf = [&](bool showsMap) {
    const Overlay now = display.OverlayIn(frame, showsMap);
    for (const TextLine& line : now.lines) {
      if (line.text.starts_with("Lap ")) {
        return line.y;
      }
    }
    return 0.0f;
  };
  CHECK(heightOf(false) == 340.0f);
  CHECK(heightOf(true) < 340.0f);
  CHECK(heightOf(true) > 0.0f);
}
