#include "app/ScreenPictures.hpp"

#include "game/Grid.hpp"
#include "game/Ticks.hpp"
#include "render/Effects.hpp"
#include "render/PropModels.hpp"

#include <algorithm>
#include <array>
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

    // The scene of a screen around the races, still without its models.
    render::Scene Stage(const math::Pose& camera, const math::Vector3& light) {
      constexpr float FARTHEST = 5000.0f;
      return {
          .camera =
              {
                  .position = camera.position,
                  .orientation = camera.orientation,
                  .far = FARTHEST,
              },
          .light = {.direction = light},
      };
    }

    // The way the menu's light shines. Original: in 0x422d30.
    math::Vector3 MenuLight() {
      return Normalized(math::Vector3{.x = -80.0f, .y = -100.0f, .z = 100.0f});
    }

    // Original: the one color of null_blu.bmp, behind the menu.
    constexpr render::Color MENU_COLOR{
        .red = 15.0f / 255.0f,
        .blue = 31.0f / 255.0f,
    };

    // The opening's ground goes over into the dark. Original: 0x41a7f0.
    constexpr render::Fog OPENING_FOG{.start = 1000.0f, .end = 5000.0f};

    std::optional<math::Pose> TurnedSign(const std::vector<game::Prop>& props) {
      const auto sign = std::ranges::find(props, game::PropKind::START_SIGN,
                                          &game::Prop::kind);
      return sign == props.end() ? std::nullopt : std::optional(sign->pose);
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

    std::string_view NameOf(MenuScreen::Choice choice) {
      switch (choice) {
        case MenuScreen::Choice::RACING:
          return NameOf(RaceMode::RACING);
        case MenuScreen::Choice::PRACTICE:
          return NameOf(RaceMode::PRACTICE);
        case MenuScreen::Choice::REPLAY:
          return NameOf(RaceMode::REPLAY);
        case MenuScreen::Choice::SETTINGS:
          return "Setting";
        case MenuScreen::Choice::EXIT:
          return "Exit";
      }
    }

    std::string_view SoundName(const game::Options& options) {
      if (options.music) {
        return options.soundEffects ? "music and effects" : "music";
      }
      return options.soundEffects ? "effects" : "off";
    }

    // Original: 0x424e00, in Menu_Draw.
    std::string_view GraphicsName(const game::Options& options) {
      constexpr std::array<std::string_view, 8> NAMES{
          "sky, objects, light",
          "sky, objects",
          "sky, light",
          "objects, light",
          "sky",
          "objects",
          "light",
          "none",
      };
      return NAMES.at(static_cast<std::size_t>(options.graphics));
    }

    std::string_view SizeName(int size) {
      constexpr std::array<std::string_view, 3> NAMES{
          "320 x 240",
          "640 x 480",
          "800 x 600",
      };
      return NAMES.at(static_cast<std::size_t>(size));
    }

    std::string SettingOf(const MenuScreen& menu,
                          const game::Options& options) {
      switch (menu.ChosenRow()) {
        case MenuScreen::SettingRow::SOUND:
          return std::format("sound: {}", SoundName(options));
        case MenuScreen::SettingRow::GRAPHICS:
          return std::format("graphics: {}", GraphicsName(options));
        case MenuScreen::SettingRow::SCREEN_SIZE:
          return std::format("screen: {}{}", SizeName(options.chosenScreenSize),
                             options.chosenScreenSize == options.screenSize
                                 ? ""
                                 : " from the next start on");
      }
    }

    std::string NameOf(const MenuScreen& menu, const game::Game& game) {
      using Page = MenuScreen::Page;
      const game::RaceSetup setup = menu.Setup();
      const std::string_view mode = NameOf(menu.Chosen());
      const bool canGoOn = menu.CanGoOn(game.Replays(), game.Saved());
      switch (menu.CurrentPage()) {
        case Page::INTRO:
        case Page::TITLE:
          return "Title (press Enter)";
        case Page::MODES:
          return std::format("Menu: {}", mode);
        case Page::MACHINES:
          return std::format("{}: machine {}", mode, setup.machine + 1);
        case Page::STAGES: {
          const int stage = setup.course.stage;
          return std::format(
              "{}: stage {}, rank {}{}", mode, stage + 1,
              RankName(
                  game.Saved().bestRanks.at(static_cast<std::size_t>(stage))),
              canGoOn ? "" : std::format(" (needs stage {} ranked)", stage));
        }
        case Page::COURSES:
          return std::format("{}: {}{}", mode, NameOf(setup.course),
                             canGoOn ? "" : " (no replay)");
        case Page::SETTINGS:
          return std::format("Setting: {}",
                             SettingOf(menu, game.Saved().options));
        case Page::TO_RACE:
          return std::format("{}: {}", mode, NameOf(setup.course));
        case Page::TO_ATTRACT:
          return "Title";
        case Page::TO_EXIT:
          return "Exit";
      }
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
      : gpu(&gpu), models(gpu, data) {
    // Brings the models of the other screens over now, not with the first
    // picture of each.
    std::vector<render::SceneItem> unused;
    for (int kind = 0; kind <= static_cast<int>(game::PropKind::ROLL); ++kind) {
      AddProp(unused, models, {.kind = static_cast<game::PropKind>(kind)});
    }
    for (int number = 0; number < game::MACHINES; ++number) {
      AddProp(unused, models,
              {.kind = game::PropKind::MACHINE, .number = number});
    }
    for (int number = 0; number < game::STAGES; ++number) {
      AddProp(unused, models,
              {.kind = game::PropKind::STAGE_BOARD, .number = number});
    }
    game::Doors doors;
    doors.Open(0.0);
    AddDoors(unused, models, doors, 1.0f, {});
  }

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
    const auto addModels = [&](render::Scene& scene, const auto& screen,
                               const math::Pose& camera,
                               const std::optional<render::Fog>& fog = {}) {
      for (const game::Prop& prop : screen.Models().At(part)) {
        AddProp(scene.items, models, prop, fog);
      }
      AddDoors(scene.items, models, screen.DoorsAhead(), part, camera);
    };
    return std::visit(
        Each{
            [&](const OpeningScreen& opening) {
              const math::Pose camera = opening.Camera().At(part);
              render::Scene scene = Stage(camera, opening.Light());
              addModels(scene, opening, camera, OPENING_FOG);
              return scene;
            },
            [&](const MenuScreen& menu) {
              const math::Pose camera = MenuScreen::Camera();
              render::Scene scene = Stage(camera, MenuLight());
              scene.background = MENU_COLOR;
              addModels(scene, menu, camera);
              return scene;
            },
            // Dressed above, both have their course.
            [&](const RaceScreen& race) {
              return course ? DrawRace(game, race, *course, part)
                            : render::Scene{};
            },
            [&](const CourseDemoScreen& demo) {
              return course ? DrawDemo(demo, *course, part) : render::Scene{};
            },
            [&](const ClosingScreen& closing) {
              const math::Pose camera = ClosingScreen::Camera();
              render::Scene scene = Stage(camera, ClosingScreen::Light());
              addModels(scene, closing, camera);
              return scene;
            },
            [](const ExitScreen& /*screen*/) { return render::Scene{}; },
        },
        game.CurrentScreen());
  }

  render::Scene ScreenPictures::DrawRace(const game::Game& game,
                                         const RaceScreen& race,
                                         const render::DrawnCourse& around,
                                         float part) {
    const float ticks = game::TicksAt(race.Ticks(), part);
    const math::Pose camera = race.Camera().At(part);
    const game::CarPicture car = race.PictureOfCar(part);
    render::Scene scene =
        around.MakeScene(camera.position, camera.orientation, ticks);
    std::optional<render::Placement> shadow;
    if (car.shadow) {
      shadow = PlacementOf(*car.shadow);
    }
    AddMachine(scene.items, models, game.Setup().machine + 1,
               PlacementOf(car.machine), shadow, car.push, ticks);
    AddRivals(scene, models, race, part, ticks);
    around.AddSearchlights(scene, ticks);
    AddDoors(scene.items, models, race.DoorsAhead(), part, camera);
    return scene;
  }

  render::Scene ScreenPictures::DrawDemo(const CourseDemoScreen& demo,
                                         const render::DrawnCourse& around,
                                         float part) {
    using Part = CourseDemoScreen::Part;
    const float ticks = game::TicksAt(demo.Ticks(), part);
    const math::Pose camera = demo.Camera().At(part);
    const std::vector<game::Prop> props = demo.Models().At(part);
    render::Scene scene;
    switch (demo.ShownPart()) {
      case Part::FLIGHT:
        scene = around.MakeOpenGround(camera.position, camera.orientation);
        break;
      case Part::TUNNEL:
        // Nothing but the sign and the tunnel, in the course's light.
        scene = around.MakeOpenGround(camera.position, camera.orientation);
        scene.items.clear();
        for (const game::Prop& prop : props) {
          AddProp(scene.items, models, prop);
        }
        break;
      case Part::DRIVE:
      case Part::SIGN:
      case Part::CLOSING:
        scene = around.MakeScene(camera.position, camera.orientation, ticks,
                                 TurnedSign(props));
        around.AddSearchlights(scene, ticks);
        break;
    }
    AddDoors(scene.items, models, demo.DoorsAhead(), part, camera);
    return scene;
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
