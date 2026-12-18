#include "app/ScreenPictures.hpp"

#include "game/Grid.hpp"
#include "game/Ticks.hpp"
#include "render/Effects.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace ace::app {

  namespace {

    using game::ClosingScreen;
    using game::CourseDemoScreen;
    using game::ExitScreen;
    using game::MenuScreen;
    using game::OpeningScreen;
    using game::RaceMode;
    using game::RaceScreen;

    // One function for each kind of screen.
    template <typename... Functions>
    struct Each : Functions... {
      using Functions::operator()...;
    };

    render::Scene Plain(const render::Color& color) {
      return {.background = color};
    }

    // Rounded up: 0 only when nothing is left.
    int SecondsIn(int ticks) {
      return static_cast<int>(
          std::ceil(static_cast<float>(ticks) / game::TICKS_PER_SECOND));
    }

    render::Placement PlacementOf(const math::Pose& pose) {
      return {.position = pose.position, .orientation = pose.orientation};
    }

    // The others, after the player's machine, as the original draws them:
    // those near the camera, without a shadow, their flames at full size.
    // Which ones is decided for each tick, from where they and the camera
    // are, not where they are drawn. Original: 0x413aeb, in Race_Draw.
    void AddRivals(render::Scene& scene, render::ModelCache& models,
                   const RaceScreen& race, float part, float ticks) {
      constexpr float FARTHEST = 4000.0f;
      const math::Vector3& camera = race.Camera().Now().position;
      for (int car = 1; car < game::CARS; ++car) {
        const math::Vector3& place =
            race.Cars().at(static_cast<std::size_t>(car)).State().pose.position;
        if (Length(place - camera) < FARTHEST) {
          AddMachine(scene.items, models, race.MachineOf(car) + 1,
                     PlacementOf(race.PictureOf(car, part).machine),
                     std::nullopt, 1.0f, ticks);
        }
      }
    }

    std::string_view NameOf(RaceMode mode) {
      switch (mode) {
        case RaceMode::RACING:
          return "Racing";
        case RaceMode::PRACTICE:
          return "Practice";
        case RaceMode::REPLAY:
          return "Replay";
      }
    }

    char RankName(game::Rank rank) {
      return rank == game::Rank::NONE
                 ? '-'
                 : static_cast<char>('A' + static_cast<int>(rank));
    }

    std::string NameOf(const game::CourseNumber& number) {
      return std::format("course {}-{}", number.stage + 1, number.course + 1);
    }

    std::string NameOf(const MenuScreen& menu, const game::Game& game) {
      if (menu.IsTitle()) {
        return "Title (press Enter)";
      }
      if (menu.Chosen() == MenuScreen::Choice::EXIT) {
        return "Menu: Exit";
      }
      const game::RaceSetup setup = menu.Setup();
      std::string name =
          std::format("Menu: {}, {}", NameOf(setup.mode), NameOf(setup.course));
      if (!menu.CanStart(game.Replays(), game.Saved())) {
        name +=
            setup.mode == RaceMode::REPLAY
                ? " (no replay)"
                : std::format(" (needs stage {} ranked)", setup.course.stage);
      }
      return name;
    }

    // Seconds and hundredths, as the original shows them: 71"04.
    // Original: 0x41458a, in Race_Draw.
    std::string TimeText(double seconds) {
      constexpr double HUNDREDTHS = 100.0;
      const auto whole = static_cast<int>(std::floor(seconds));
      const int hundredths =
          static_cast<int>(seconds * HUNDREDTHS) % static_cast<int>(HUNDREDTHS);
      return std::format("{}\"{:02}", whole, hundredths);
    }

    // Two choices side by side, the chosen one marked as the original
    // marks it.
    std::string Choices(std::string_view first, std::string_view second,
                        bool isSecond) {
      return isSecond ? std::format("{} <<{}>>", first, second)
                      : std::format("<<{}>> {}", first, second);
    }

    // The words of info.bmp.
    std::string_view TextOf(RaceScreen::Word word) {
      using Word = RaceScreen::Word;
      switch (word) {
        case Word::START:
          return "Start";
        case Word::COURSE_OUT:
          return "Course out";
        case Word::TIME_OUT:
          return "Time out";
        case Word::POWER_DOWN:
          return "Power down";
        case Word::GOAL:
          return "Goal!";
        case Word::GAME_OVER:
          return "Game over";
        case Word::CONGRATULATION:
          return "Congratulation!";
      }
    }

    // The race's figures and the bests they beat, under the results.
    std::string FiguresOf(const RaceScreen& race, const game::Game& game) {
      const game::CourseRecord& record =
          game.Saved().RecordOf(game.Setup().course);
      const double time = race.Clock().Time();
      const bool keeps = game.Setup().mode != RaceMode::REPLAY;
      return std::format("time {}{}, best lap {}{}, place {}/{}",
                         TimeText(time),
                         keeps && time < record.raceTime ? " (best!)" : "",
                         TimeText(race.BestLap()),
                         keeps && race.BestLap() < record.lap ? " (best!)" : "",
                         race.FinishingPlace(), game::CARS);
    }

    std::string StateOf(const RaceScreen& race, const game::Game& game) {
      using Phase = RaceScreen::Phase;
      const game::Course& course = game.CurrentCourse();
      const game::CarState& car = race.PlayersCar().State();
      switch (race.CurrentPhase()) {
        case Phase::FLY_BY:
          return "fly-by";
        case Phase::RACE:
          return std::format(
              "lap {}/{}, place {}/{}, {} left, power {}", car.lap, course.laps,
              race.PlaceInRace(course), game::CARS,
              TimeText(std::max(race.Clock().TimeLeft(course), 0.0)),
              static_cast<int>(std::ceil(std::max(car.power, 0.0f))));
        case Phase::PAUSE:
          return "Pause: " + Choices(game.Setup().mode == RaceMode::REPLAY
                                         ? "Continue Replay"
                                         : "Continue Game",
                                     "Return Menu", race.IsLeaving());
        case Phase::LEAVING:
          return "Return Menu";
        case Phase::FAILURE: {
          std::string text(TextOf(RaceScreen::WordOf(race.FailureOf())));
          if (game.Setup().mode == RaceMode::RACING) {
            text += std::format(", machines left {}", game.Setup().retries);
          }
          if (race.CurrentEndingStep() == RaceScreen::EndingStep::WAITING) {
            text += " (Enter goes on)";
          }
          return text;
        }
        case Phase::GAME_OVER:
          return std::string(TextOf(RaceScreen::Word::GAME_OVER));
        case Phase::RESULTS:
          switch (race.CurrentResultStep()) {
            case RaceScreen::ResultStep::GOAL:
              return std::format("{} {}", TextOf(RaceScreen::Word::GOAL),
                                 FiguresOf(race, game));
            case RaceScreen::ResultStep::FIGURES:
              return "Result: " + FiguresOf(race, game) + " (Enter goes on)";
            case RaceScreen::ResultStep::REPLAY_QUESTION:
              return "Save the replay data? " +
                     Choices("Save Replay", "Don't Save", race.IsDeclining());
            case RaceScreen::ResultStep::NEXT_COURSE:
              return "Try Next Stage!";
            case RaceScreen::ResultStep::CONGRATULATION:
              return std::string(TextOf(RaceScreen::Word::CONGRATULATION));
            case RaceScreen::ResultStep::TAKEN:
              break;
          }
          return "Result";
        case Phase::CLOSING:
          return "Result";
      }
    }

  }  // namespace

  ScreenPictures::ScreenPictures(const render::Gpu& gpu,
                                 const std::filesystem::path& data)
      : gpu(&gpu), models(gpu, data) {}

  void ScreenPictures::Prepare(const game::Course& next) {
    // Built when the race or course demo dresses it.
    loaded = next;
    dressing.reset();
    course.reset();
    // Brings the models of every machine over now, while time stands
    // still, not with the first picture: the others show any of them.
    std::vector<render::SceneItem> unused;
    for (int machine = 1; machine <= game::MACHINES; ++machine) {
      AddMachine(unused, models, machine, {}, render::Placement{}, 0.0f, 0.0f);
    }
  }

  bool ScreenPictures::Dress(const game::Game& game) {
    const game::CourseDressing* next = std::visit(
        Each{
            [](const RaceScreen& race) { return &race.Dressing(); },
            [](const CourseDemoScreen& demo) { return &demo.Dressing(); },
            [](const auto& /*other*/) {
              return static_cast<const game::CourseDressing*>(nullptr);
            },
        },
        game.CurrentScreen());
    if (next == nullptr || !loaded || dressing == *next) {
      return false;
    }
    dressing = *next;
    course.emplace(*gpu, *loaded, models, next->searchlights, next->tinted);
    return true;
  }

  render::Scene ScreenPictures::Draw(const game::Game& game, float part) {
    // The app dresses the course before, to restart its clock after.
    Dress(game);
    const auto drive = [&](const auto& screen) {
      const float ticks = game::TicksAt(screen.Ticks(), part);
      const math::Pose camera = screen.Camera().At(part);
      const game::CarPicture car = screen.PictureOfCar(part);
      render::Scene scene =
          course->MakeScene(camera.position, camera.orientation, ticks);
      std::optional<render::Placement> shadow;
      if (car.shadow) {
        shadow = PlacementOf(*car.shadow);
      }
      AddMachine(scene.items, models, game.Setup().machine + 1,
                 PlacementOf(car.machine), shadow, car.push, ticks);
      return scene;
    };
    return std::visit(
        Each{
            [](const OpeningScreen& /*screen*/) {
              return Plain({.red = 0.1f, .green = 0.1f, .blue = 0.4f});
            },
            [](const MenuScreen& menu) {
              return menu.IsTitle()
                         ? Plain({.red = 0.0f, .green = 0.3f, .blue = 0.3f})
                         : Plain({.red = 0.1f, .green = 0.4f, .blue = 0.1f});
            },
            [&](const RaceScreen& race) {
              render::Scene scene = drive(race);
              const float ticks = game::TicksAt(race.Ticks(), part);
              AddRivals(scene, models, race, part, ticks);
              course->AddSearchlights(scene, ticks);
              return scene;
            },
            [&](const CourseDemoScreen& demo) {
              render::Scene scene = drive(demo);
              course->AddSearchlights(scene, game::TicksAt(demo.Ticks(), part));
              return scene;
            },
            [](const ClosingScreen& /*screen*/) {
              return Plain({.red = 0.5f, .green = 0.3f, .blue = 0.0f});
            },
            [](const ExitScreen& /*screen*/) { return Plain({}); },
        },
        game.CurrentScreen());
  }

  std::string ScreenName(const game::Game& game) {
    const game::RaceSetup& setup = game.Setup();
    return std::visit(
        Each{
            [](const OpeningScreen& opening) {
              return std::format("Opening, {} s left (Enter skips)",
                                 SecondsIn(opening.TicksLeft()));
            },
            [&](const MenuScreen& menu) { return NameOf(menu, game); },
            [&](const RaceScreen& race) {
              return std::format("{}: {} - {}", NameOf(setup.mode),
                                 NameOf(setup.course), StateOf(race, game));
            },
            [&](const CourseDemoScreen& /*screen*/) {
              return std::format("Course demo: {}", NameOf(setup.course));
            },
            [](const ClosingScreen& closing) {
              return std::format("Closing sequence, rank {}, {} s left",
                                 RankName(closing.StageRank()),
                                 SecondsIn(closing.TicksLeft()));
            },
            [](const ExitScreen& /*screen*/) { return std::string("Exit"); },
        },
        game.CurrentScreen());
  }

}  // namespace ace::app
