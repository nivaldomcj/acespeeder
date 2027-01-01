#include "app/overlay/GlowingWords.hpp"
#include "app/overlay/Overlay.hpp"
#include "app/overlay/RaceMap.hpp"
#include "game/car/Grid.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <string>

// Original: 0x413290, Race_Draw, which Ghidra shows as a part of 0x41cc20.
namespace ace::app {

  namespace {

    using assets::GameText;
    using assets::Text;
    using game::RaceMode;
    using game::RaceScreen;
    using render::Align;
    using render::Color;
    using render::TextLine;
    using render::WHITE;

    constexpr Color LIGHT_BLUE{.red = 0.7f, .green = 0.7f, .blue = 1.0f};

    // Below, x and y are the corner of the picture that the original has of
    // each number or label. A digit is in the middle of its picture, so that
    // it stays there when another one changes.

    TextLine LargeDigit(int digit, float x, float y) {
      return LineFor({
          .text = std::to_string(digit),
          .x = x + 16.0f,
          .line = y + 29.0f,
          .height = 25.0f,
          .color = NUMBERS_COLOR,
      });
    }

    TextLine Small(const std::string& text, float x, float y) {
      return LineFor({
          .text = text,
          .x = x + 10.0f,
          .line = y + 18.0f,
          .height = 16.0f,
          .color = NUMBERS_COLOR,
      });
    }

    TextLine SmallDigit(int digit, float x, float y) {
      return Small(std::to_string(digit), x, y);
    }

    // Between two numbers, with less room than they have.
    TextLine Slash(float x, float y) {
      TextLine slash = Small("/", x, y);
      slash.stretch = 0.7f;
      return slash;
    }

    TextLine Label(const std::string& text, float x, float y) {
      return LineFor({
          .text = text,
          .x = x + 2.0f,
          .line = y + 15.0f,
          .height = 13.0f,
          .align = Align::LEFT,
      });
    }

    TextLine MachinesWord(float x, float y) {
      return Label("Machine", x + 1.0f, y + 2.0f);
    }

    // A time with two digits of hundredths; the original has a text of its
    // own for those below 10.
    std::string TimeText(const GameText& texts, double seconds, Text usual,
                         Text belowTen) {
      constexpr double HUNDREDTHS = 100.0;
      const std::array numbers{
          static_cast<int>(std::floor(seconds)),
          static_cast<int>(seconds * HUNDREDTHS) % static_cast<int>(HUNDREDTHS),
      };
      return texts.Get(numbers.back() < 10 ? belowTen : usual, numbers);
    }

    // Two choices side by side. The chosen one blinks between two forms.
    void AddChoices(Overlay& overlay, const std::string& first,
                    const std::string& second, float firstX, float secondX) {
      constexpr float Y = 230.0f;
      constexpr float SIZE = 12.0f;
      overlay.lines.push_back({
          .text = first,
          .x = firstX,
          .y = Y,
          .size = SIZE,
          .align = Align::CENTER,
      });
      overlay.lines.push_back({
          .text = second,
          .x = secondX,
          .y = Y,
          .size = SIZE,
          .align = Align::CENTER,
      });
    }

    bool IsMarked(const RaceScreen& race) {
      return IsMarkedAt(race.ScreenTime());
    }

    TextLine ViewLine(int view, float y) {
      return {
          .text = std::format("Camera: {}", CameraViewText(view)),
          .x = 320.0f,
          .y = y,
          .size = 16.0f,
          .align = Align::CENTER,
      };
    }

    // In the middle of the picture, for a moment after the player picked one,
    // or below the word Start while that is there.
    void AddView(Overlay& overlay, const RaceScreen& race) {
      constexpr float MIDDLE = 224.0f;
      constexpr float APART = 8.0f;
      const std::optional<int> view = race.ViewShown();
      if (!view) {
        return;
      }
      const float below =
          BigWord({.word = RaceScreen::Word::START, .progress = 1.0f}, 0.0f)
              .to.bottom +
          APART;
      overlay.lines.push_back(
          ViewLine(*view, race.MessageShown() ? below : MIDDLE));
    }

    // How far the display goes to the left or the right of its place in the
    // original between these two heights.
    float ToLeft(const Room& room, float top, float bottom) {
      return room.Left(top, bottom);
    }

    float ToRight(const Room& room, float top, float bottom) {
      return room.Right(top, bottom) - render::SCREEN_WIDTH;
    }

    void AddTitle(Overlay& overlay, const game::RaceSetup& setup,
                  const game::CourseRecord& record, const GameText& texts,
                  const Room& room) {
      constexpr float SIZE = 12.0f;
      // Where they have to go up, they stay clear of the word Start too.
      const render::Rectangle start =
          BigWord({.word = RaceScreen::Word::START, .progress = 1.0f}, 0.0f).to;
      // Both best times, at their longest.
      const render::Rectangle times = room.Without(start).AtRight(
          {.left = 420.0f, .top = 340.0f, .right = 590.0f, .bottom = 394.0f});
      overlay.lines.push_back({
          .text = StageText(texts, Text::RACE_STAGE, setup.course.stage,
                            setup.course.course),
          .x = 50.0f + ToLeft(room, 50.0f, 150.0f),
          .y = 50.0f,
          .size = 50.0f,
      });
      overlay.lines.push_back({
          .text = TimeText(texts, record.raceTime, Text::RACE_BEST_TIME,
                           Text::RACE_BEST_TIME_ZERO),
          .x = times.right,
          .y = times.top,
          .size = SIZE,
          .align = Align::RIGHT,
      });
      overlay.lines.push_back({
          .text = TimeText(texts, record.lap, Text::RACE_BEST_LAP,
                           Text::RACE_BEST_LAP_ZERO),
          .x = times.right,
          .y = times.top + 30.0f,
          .size = SIZE,
          .align = Align::RIGHT,
      });
    }

    // left: of the display, as in the two after it.
    void AddTimeLeft(Overlay& overlay, double seconds, float left) {
      const auto digit = [seconds](double part) {
        return static_cast<int>(std::floor(seconds * part)) % 10;
      };
      overlay.lines.push_back(Label("Time", left, 24.0f));
      overlay.lines.push_back(LargeDigit(digit(0.01), left, 40.0f));
      overlay.lines.push_back(LargeDigit(digit(0.1), left + 30.0f, 40.0f));
      overlay.lines.push_back(LargeDigit(digit(1.0), left + 60.0f, 40.0f));
      overlay.lines.push_back(SmallDigit(digit(10.0), left + 92.0f, 51.0f));
      overlay.lines.push_back(SmallDigit(digit(100.0), left + 112.0f, 51.0f));
    }

    // One of how many, under its label.
    void AddShare(Overlay& overlay, const std::string& label, int number,
                  int count, float left, float top) {
      overlay.lines.push_back(Label(label, left, top));
      overlay.lines.push_back(LargeDigit(number, left, top + 16.0f));
      overlay.lines.push_back(Slash(left + 25.0f, top + 27.0f));
      overlay.lines.push_back(SmallDigit(count, left + 40.0f, top + 27.0f));
    }

    // In the middle of the power's bar, whose corner is x and y. The original
    // has no number there.
    TextLine PowerLine(const std::string& text, float x, float y) {
      return LineFor({
          .text = text,
          .x = x + 100.0f,
          .line = y + 23.0f,
          .height = 14.0f,
      });
    }

    // A window 200 wide that slides along a bar of two colors: the first
    // shows the power left.
    void AddPower(Overlay& overlay, float power, const Room& room) {
      constexpr float WINDOW = 200.0f;
      constexpr float BAR = 420.0f;
      constexpr float Y = 20.0f;
      const float left =
          std::clamp(std::trunc(210.0f - 2.0f * power), 0.0f, BAR - WINDOW);
      const float x = 420.0f + ToRight(room, Y, 52.0f);
      overlay.pictures.push_back(
          At(Sheet::POWER,
             {.left = left, .right = left + WINDOW, .bottom = 32.0f}, x, Y));
      overlay.lines.push_back(PowerLine(PowerText(power), x, Y));
    }

    // In a replay, in the gauge's place: its own word and the game's name
    // take turns.
    void AddReplayLabel(Overlay& overlay, double time, const GameText& texts,
                        const Room& room) {
      const bool isReplay = static_cast<int>(time) % 150 < 76;
      overlay.lines.push_back({
          .text = texts.Get(isReplay ? Text::RACE_REPLAY : Text::GAME_NAME),
          .x = 600.0f + ToRight(room, 420.0f, 460.0f),
          .y = 420.0f,
          .size = 20.0f,
          .color = isReplay ? Color{.red = 0.2f, .green = 1.0f, .blue = 0.2f}
                            : Color{.red = 1.0f, .green = 0.2f, .blue = 0.2f},
          .align = Align::RIGHT,
      });
    }

    // The time of the lap just driven, blinking for a while.
    void AddLapTime(Overlay& overlay, double seconds, const GameText& texts,
                    const Room& room) {
      constexpr float X = 470.0f;
      constexpr float HALF = 55.0f;
      const render::Rectangle place = room.Above({
          .left = X - HALF,
          .top = 340.0f,
          .right = X + HALF,
          .bottom = 364.0f,
      });
      overlay.lines.push_back({
          .text = TimeText(texts, seconds, Text::RACE_LAP_TIME,
                           Text::RACE_LAP_TIME_ZERO),
          .x = X,
          .y = place.top,
          .size = 12.0f,
          .color = LIGHT_BLUE,
          .align = Align::CENTER,
      });
    }

    // For 3 units of some clock, 60 hundredths of each.
    bool IsLapTimeOn(double since) {
      return since < 3.0 && static_cast<int>(since * 100.0) % 100 < 60;
    }

    void AddRaceDisplay(Overlay& overlay, const RaceScreen& race,
                        const game::Course& course,
                        const game::RaceSetup& setup, const GameText& texts,
                        const Room& room, bool showsMap) {
      constexpr float EDGE = 20.0f;
      if (setup.mode == RaceMode::REPLAY) {
        AddReplayLabel(overlay, race.ScreenTime(), texts, room);
      } else {
        AddPower(overlay, race.PlayersCar().State().power, room);
      }
      // One column: a button over a part of it moves it all.
      const float left = EDGE + ToLeft(room, 24.0f, 172.0f);
      AddTimeLeft(overlay, std::max(race.Clock().TimeLeft(course), 0.0), left);
      const int lap = race.PlayersCar().State().lap;
      AddShare(overlay, "Pos", race.PlaceInRace(course), game::CARS, left,
               74.0f);
      AddShare(overlay, "Lap", lap, course.laps, left, 124.0f);
      if (setup.mode == RaceMode::RACING) {
        const render::Rectangle row = room.AtLeft(
            {.left = EDGE, .top = 450.0f, .right = 160.0f, .bottom = 470.0f});
        overlay.lines.push_back(MachinesWord(row.left, row.top));
        overlay.lines.push_back(
            SmallDigit(setup.retries, row.left + 120.0f, row.top));
      }
      if (lap > 1) {
        const double since = race.Clock().LapTime(lap);
        if (IsLapTimeOn(since)) {
          // In a small window the map can be as high up.
          AddLapTime(
              overlay, race.Clock().LapTime(lap - 1), texts,
              showsMap ? room.Without(MapPlace(setup.mode, room)) : room);
        }
      }
    }

    void AddFigures(Overlay& overlay, const RaceScreen& race,
                    const game::RaceSetup& setup,
                    const game::CourseRecord& record, const GameText& texts) {
      constexpr Color PALE{
          .red = 200.0f / 255.0f,
          .green = 200.0f / 255.0f,
          .blue = 1.0f,
      };
      const bool keeps = setup.mode != RaceMode::REPLAY;
      overlay.lines.push_back({
          .text = texts.Get(Text::RESULT_TITLE),
          .x = 320.0f,
          .y = 85.0f,
          .size = 36.0f,
          .align = Align::CENTER,
      });
      const auto add = [&](Text label, const std::string& value, float y) {
        constexpr float SIZE = 16.0f;
        overlay.lines.push_back({
            .text = texts.Get(label),
            .x = 150.0f,
            .y = y,
            .size = SIZE,
            .color = PALE,
        });
        overlay.lines.push_back({
            .text = value,
            .x = 490.0f,
            .y = y,
            .size = SIZE,
            .color = PALE,
            .align = Align::RIGHT,
        });
      };
      const auto time = [&](double seconds, double best) {
        return keeps && seconds < best
                   ? TimeText(texts, seconds, Text::RESULT_NEW_TIME,
                              Text::RESULT_NEW_TIME_ZERO)
                   : TimeText(texts, seconds, Text::RESULT_TIME,
                              Text::RESULT_TIME_ZERO);
      };
      add(Text::RESULT_TOTAL_TIME, time(race.Clock().Time(), record.raceTime),
          210.0f);
      add(Text::RESULT_BEST_LAP, time(race.BestLap(), record.lap), 260.0f);
      add(Text::RESULT_POSITION,
          texts.Get(Text::RESULT_POSITION_VALUE,
                    std::array{race.FinishingPlace()}),
          310.0f);
    }

    void AddSaveQuestion(Overlay& overlay, const RaceScreen& race,
                         const GameText& texts) {
      overlay.lines.push_back({
          .text = texts.Get(Text::SAVE_QUESTION),
          .x = 320.0f,
          .y = 160.0f,
          .size = 12.0f,
          .align = Align::CENTER,
      });
      const bool isMarked = IsMarked(race);
      const bool isNo = race.IsDeclining();
      AddChoices(
          overlay,
          texts.Get(isMarked && !isNo ? Text::SAVE_YES_SELECTED
                                      : Text::SAVE_YES),
          texts.Get(isMarked && isNo ? Text::SAVE_NO_SELECTED : Text::SAVE_NO),
          220.0f, 420.0f);
    }

    void AddPause(Overlay& overlay, const RaceScreen& race,
                  const game::RaceSetup& setup, const GameText& texts) {
      overlay.lines.push_back({
          .text = texts.Get(Text::PAUSE_TITLE),
          .x = 320.0f,
          .y = 160.0f,
          .size = 14.0f,
          .align = Align::CENTER,
      });
      const bool isMarked = IsMarkedAt(race.PauseTime());
      const bool isReplay = setup.mode == RaceMode::REPLAY;
      const Text usual =
          isReplay ? Text::PAUSE_CONTINUE_REPLAY : Text::PAUSE_CONTINUE_GAME;
      const Text marked = isReplay ? Text::PAUSE_CONTINUE_REPLAY_SELECTED
                                   : Text::PAUSE_CONTINUE_GAME_SELECTED;
      const bool leaves = race.IsLeaving();
      AddChoices(overlay, texts.Get(isMarked && !leaves ? marked : usual),
                 texts.Get(isMarked && leaves ? Text::PAUSE_RETURN_SELECTED
                                              : Text::PAUSE_RETURN),
                 210.0f, 430.0f);
    }

    void AddResults(Overlay& overlay, const RaceScreen& race,
                    const game::Course& course, const game::RaceSetup& setup,
                    const game::CourseRecord& record, const GameText& texts,
                    const Room& room) {
      using Step = RaceScreen::ResultStep;
      switch (race.CurrentResultStep()) {
        case Step::GOAL: {
          if (IsLapTimeOn(race.ScreenTime() * 0.02)) {
            AddLapTime(overlay, race.Clock().LapTime(course.laps), texts, room);
          }
          break;
        }
        case Step::FIGURES:
          AddFigures(overlay, race, setup, record, texts);
          break;
        case Step::REPLAY_QUESTION:
          AddSaveQuestion(overlay, race, texts);
          break;
        case Step::NEXT_COURSE:
          overlay.lines.push_back({
              .text = texts.Get(Text::RACE_NEXT_STAGE),
              .x = 320.0f,
              .y = 300.0f,
              .size = 25.0f,
              .align = Align::CENTER,
          });
          break;
        case Step::TAKEN:
        case Step::CONGRATULATION:
          break;
      }
    }

  }  // namespace

  std::string_view CameraViewText(int view) {
    constexpr std::array<std::string_view, game::Options::CAMERA_VIEWS> NAMES{
        "NEAR",
        "NORMAL",
        "FAR",
        "VERY FAR",
    };
    return NAMES.at(static_cast<std::size_t>(view));
  }

  std::string PowerText(float power) {
    const int percent = static_cast<int>(std::max(power, 0.0f));
    return std::format("{}%", power > 0.0f ? std::max(percent, 1) : 0);
  }

  Overlay RaceLetters(const GameText& texts) {
    constexpr int DIGITS = 10;
    Overlay overlay;
    for (int digit = 0; digit < DIGITS; ++digit) {
      overlay.lines.push_back(LargeDigit(digit, 0.0f, 0.0f));
      overlay.lines.push_back(SmallDigit(digit, 0.0f, 0.0f));
    }
    overlay.lines.push_back(Slash(0.0f, 0.0f));
    for (const char* const label : {"Time", "Pos", "Lap"}) {
      overlay.lines.push_back(Label(label, 0.0f, 0.0f));
    }
    overlay.lines.push_back(MachinesWord(0.0f, 0.0f));
    overlay.lines.push_back(PowerLine("0123456789%", 0.0f, 0.0f));
    AddLapTime(overlay, 0.0, texts, {});
    TextLine digits = overlay.lines.back();
    digits.text = "0123456789";
    overlay.lines.push_back(digits);
    for (int view = 0; view < game::Options::CAMERA_VIEWS; ++view) {
      overlay.lines.push_back(ViewLine(view, 0.0f));
    }
    // Both words of a replay's label.
    for (const double time : {0.0, 100.0}) {
      AddReplayLabel(overlay, time, texts, {});
    }
    return overlay;
  }

  Overlay RaceOverlay(const RaceScreen& race, const game::Course& course,
                      const game::RaceSetup& setup, const game::SaveData& save,
                      const GameText& texts, float part,
                      const PictureFrame& frame) {
    using Phase = RaceScreen::Phase;
    using EndingStep = RaceScreen::EndingStep;
    const game::CourseRecord& record = save.RecordOf(setup.course);
    Overlay overlay;
    if (const auto message = race.MessageShown(part)) {
      overlay.pictures.push_back(BigWord(*message, frame.margin));
    }
    switch (race.CurrentPhase()) {
      case Phase::FLY_BY:
        AddTitle(overlay, setup, record, texts, frame.room);
        AddView(overlay, race);
        break;
      case Phase::RACE:
        AddRaceDisplay(overlay, race, course, setup, texts, frame.room,
                       save.options.showsMap);
        AddView(overlay, race);
        break;
      case Phase::PAUSE:
        AddPause(overlay, race, setup, texts);
        break;
      case Phase::RESULTS:
        AddResults(overlay, race, course, setup, record, texts, frame.room);
        break;
      case Phase::FAILURE:
        if (setup.mode == RaceMode::RACING &&
            race.CurrentEndingStep() == EndingStep::WAITING) {
          constexpr float Y = 380.0f;
          overlay.lines.push_back(MachinesWord(250.0f, Y));
          overlay.lines.push_back(SmallDigit(setup.retries, 370.0f, Y));
        }
        break;
      case Phase::GAME_OVER:
        if (race.CurrentEndingStep() == EndingStep::WAITING) {
          overlay.lines.push_back({
              .text = texts.Get(Text::RACE_TRY_AGAIN),
              .x = 320.0f,
              .y = 360.0f,
              .size = 24.0f,
              .color = LIGHT_BLUE,
              .align = Align::CENTER,
          });
        }
        break;
      case Phase::LEAVING:
      case Phase::CLOSING:
        break;
    }
    return overlay;
  }

}  // namespace ace::app
