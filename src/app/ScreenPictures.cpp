#include "app/ScreenPictures.hpp"

#include "game/Ticks.hpp"
#include "render/Effects.hpp"

#include <cmath>
#include <format>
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

  void ScreenPictures::Prepare(const game::Course& next, int machine) {
    course.emplace(*gpu, next, models);
    // Brings its models over now, while time stands still, not with the
    // first picture.
    std::vector<render::SceneItem> unused;
    AddMachine(unused, models, machine + 1, {}, 0.0f, 0.0f);
  }

  render::Scene ScreenPictures::Draw(const game::Game& game, float part) {
    const auto drive = [&](const auto& screen) {
      const float ticks = game::TicksAt(screen.Ticks(), part);
      const math::Pose camera = screen.Ride().Camera().At(part);
      const math::Pose machine = screen.Ride().Machine().At(part);
      render::Scene scene =
          course->MakeScene(camera.position, camera.orientation, ticks);
      AddMachine(
          scene.items, models, game.Setup().machine + 1,
          {.position = machine.position, .orientation = machine.orientation},
          1.0f, ticks);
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
            [&](const RaceScreen& race) { return drive(race); },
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
