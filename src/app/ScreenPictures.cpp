#include "app/ScreenPictures.hpp"

#include "game/Grid.hpp"
#include "game/Ticks.hpp"
#include "render/Effects.hpp"

#include <cmath>
#include <format>
#include <optional>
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

    std::string NameOf(const game::CourseNumber& number) {
      return std::format("course {}-{}", number.stage + 1, number.course + 1);
    }

    std::string NameOf(const MenuScreen& menu) {
      if (menu.IsTitle()) {
        return "Title (press Enter)";
      }
      if (menu.Chosen() == MenuScreen::Choice::EXIT) {
        return "Menu: Exit";
      }
      const game::RaceSetup setup = menu.Setup();
      return std::format("Menu: {}, {}", NameOf(setup.mode),
                         NameOf(setup.course));
    }

  }  // namespace

  ScreenPictures::ScreenPictures(const render::Gpu& gpu,
                                 const std::filesystem::path& data)
      : gpu(&gpu), models(gpu, data) {}

  void ScreenPictures::Prepare(const game::Course& next) {
    course.emplace(*gpu, next, models);
    // Brings the models of every machine over now, while time stands
    // still, not with the first picture: the others show any of them.
    std::vector<render::SceneItem> unused;
    for (int machine = 1; machine <= game::MACHINES; ++machine) {
      AddMachine(unused, models, machine, {}, render::Placement{}, 0.0f, 0.0f);
    }
  }

  render::Scene ScreenPictures::Draw(const game::Game& game, float part) {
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
              return scene;
            },
            [&](const CourseDemoScreen& demo) { return drive(demo); },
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
            [](const MenuScreen& menu) { return NameOf(menu); },
            [&](const RaceScreen& /*screen*/) {
              return std::format("{}: {}", NameOf(setup.mode),
                                 NameOf(setup.course));
            },
            [&](const CourseDemoScreen& /*screen*/) {
              return std::format("Course demo: {}", NameOf(setup.course));
            },
            [](const ClosingScreen& closing) {
              return std::format("Closing sequence, {} s left",
                                 SecondsIn(closing.TicksLeft()));
            },
            [](const ExitScreen& /*screen*/) { return std::string("Exit"); },
        },
        game.CurrentScreen());
  }

}  // namespace ace::app
