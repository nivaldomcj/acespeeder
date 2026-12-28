// The feel list (docs/original.md, Feel) measured in the port: each value
// next to the original's and within its tolerance. It prints them too:
//
//   ace_game_tests "[feel]"
//
// What moves all the time is compared tick by tick elsewhere: the cameras of
// whole races in CameraReferenceTest.cpp, the menu's pages and the other
// screens in ScreenReferenceTest.cpp. The steps of the results are in
// RaceScreenTest.cpp.
#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "assets/player/ReplayFile.hpp"
#include "game/GamePlayer.hpp"
#include "game/MadeCourse.hpp"
#include "game/StraightRun.hpp"
#include "game/camera/PlayersCamera.hpp"
#include "game/screens/CourseDemoScreen.hpp"
#include "game/screens/MenuScreen.hpp"
#include "game/screens/OpeningScreen.hpp"
#include "game/screens/RaceScreen.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using ace::game::Car;
using ace::game::CarInput;
using ace::game::CarState;
using ace::game::Control;
using ace::game::Controls;
using ace::game::ControlSet;
using ace::game::Course;
using ace::game::CourseDemoScreen;
using ace::game::CourseNumber;
using ace::game::MenuScreen;
using ace::game::RaceMode;
using ace::game::RaceScreen;
using ace::game::RaceSetup;
using ace::game::Replay;
using ace::tests::StraightRun;
using ace::tests::TicksUntilOver;
using Phase = ace::game::RaceScreen::Phase;

namespace {

  constexpr CarInput BUTTON{.button = true};
  // The original's cars move by this many times their speed each tick.
  constexpr float MOVE = 1.65f;

  // The tolerances (docs/original.md, "Feel"): physics and laps, the camera,
  // ticks.
  constexpr double PHYSICS = 0.02;
  constexpr double CAMERA = 0.05;
  constexpr double TICKS = 2.0;

  // The head of a list, whose rows are printed as they are checked.
  void Title(std::string_view title) {
    std::cout << std::format("\n{:<50} {:>9} {:>9} {:>9}\n", title, "original",
                             "port", "apart");
  }

  void Row(const std::string& item, double original, double port,
           double allowed, const std::string& apart) {
    const bool isIn = std::abs(port - original) <= allowed;
    std::cout << std::format("{:<50} {:>9.5g} {:>9.5g} {:>9}{}\n", item,
                             original, port, apart, isIn ? "" : "  OUT");
    INFO(item);
    CHECK(isIn);
  }

  // part: the tolerance, of the original's value.
  void Near(const std::string& item, double original, double port,
            double part) {
    Row(item, original, port, std::abs(original) * part,
        std::format("{:+.1f} %", (port / original - 1.0) * 100.0));
  }

  void Ticks(const std::string& item, int original, int port) {
    Row(item, original, port, TICKS, std::format("{:+}", port - original));
  }

  // Something that is at most this far from the original's.
  void Within(const std::string& item, double port, double most) {
    Row(item, 0.0, port, most, std::format("{:.3f}", port));
  }

  // What the original's law gives for a machine's top thrust.
  struct Driving {
    float topSpeed = 0.0f;
    // From rest to 90 % and 99 % of it.
    int to90 = 0;
    int to99 = 0;
    // From top speed to half and to a tenth.
    int toHalf = 0;
    int toTenth = 0;
  };

  Driving DrivingOf(int machine) {
    constexpr Driving WEAK{
        .topSpeed = 57.85f,
        .to90 = 39,
        .to99 = 57,
        .toHalf = 23,
        .toTenth = 39,
    };
    constexpr Driving MIDDLE{
        .topSpeed = 61.26f,
        .to90 = 40,
        .to99 = 58,
        .toHalf = 24,
        .toTenth = 40,
    };
    constexpr Driving STRONG{
        .topSpeed = 64.66f,
        .to90 = 42,
        .to99 = 60,
        .toHalf = 25,
        .toTenth = 42,
    };
    constexpr Driving STRONGEST{
        .topSpeed = 68.06f,
        .to90 = 43,
        .to99 = 61,
        .toHalf = 26,
        .toTenth = 43,
    };
    constexpr std::array MACHINES{
        STRONG, WEAK, MIDDLE, STRONGEST, WEAK, STRONG, MIDDLE, STRONGEST,
    };
    return MACHINES.at(static_cast<std::size_t>(machine));
  }

  void Drive(int machine) {
    const Driving original = DrivingOf(machine);
    const auto name = [machine](std::string_view what) {
      return std::format("machine {}: {}", machine, what);
    };
    StraightRun run(machine);
    const int to90 = run.TicksTo(0.9f * original.topSpeed, BUTTON);
    const int to99 = to90 + run.TicksTo(0.99f * original.topSpeed, BUTTON);
    run.Tick(BUTTON, 100);
    Near(name("top speed, units a tick"), original.topSpeed, run.Speed(),
         PHYSICS);
    Ticks(name("ticks from rest to 90 %"), original.to90, to90);
    Ticks(name("ticks from rest to 99 %"), original.to99, to99);
    const int toHalf = run.TicksTo(0.5f * original.topSpeed, {});
    const int toTenth = toHalf + run.TicksTo(0.1f * original.topSpeed, {});
    Ticks(name("ticks coasting to half"), original.toHalf, toHalf);
    Ticks(name("ticks coasting to a tenth"), original.toTenth, toTenth);
    run.Tick({}, 100);
    Within(name("units a tick left in the end"), run.Speed(), 0.01);
    Within(name("power it took"), ace::game::FULL_POWER - run.State().power,
           0.0);
  }

  float HeadingOf(const CarState& car) {
    const ace::math::Vector3& nose = car.pose.orientation.forward;
    return std::atan2(nose.x, nose.z);
  }

  // side: -1 for left, 1 for right.
  void Turn(float side) {
    constexpr float LOCK = 0.03f;
    const CarInput input{.left = side < 0.0f, .right = side > 0.0f};
    const auto name = [side](std::string_view what) {
      return std::format("{}: {}", side < 0.0f ? "left" : "right", what);
    };
    StraightRun run(0);
    int toLock = 0;
    while (side * run.State().steering < LOCK && toLock < 100) {
      run.Tick(input);
      ++toLock;
    }
    Ticks(name("ticks to full lock"), 8, toLock);
    const float before = HeadingOf(run.State());
    run.Tick(input, 10);
    Near(name("turn at full lock, radians a tick"), side * 0.045,
         (HeadingOf(run.State()) - before) / 10.0f, PHYSICS);
    run.Tick(input, 50);
    Near(name("slide at full lock, units a tick"), 3.1, run.Speed(), PHYSICS);
    const float held = run.State().steering;
    run.Tick({});
    Near(name("steering kept in a tick after it"), 0.8,
         run.State().steering / held, PHYSICS);
  }

  void Start(int machine) {
    const auto name = [machine](std::string_view what) {
      return std::format("machine {}: {}", machine, what);
    };
    StraightRun run(machine);
    run.Launch();
    Near(name("flying start, units a tick"), 49.5,
         Length(run.State().velocity) * MOVE, PHYSICS);
    float fastest = 0.0f;
    int when = 0;
    for (int tick = 1; tick <= 60; ++tick) {
      run.Tick({});
      if (run.Speed() > fastest) {
        fastest = run.Speed();
        when = tick;
      }
    }
    Near(name("then, without a key, at most"), 56.0, fastest, PHYSICS);
    Ticks(name("which it reaches in ticks"), 6, when);
  }

  // Going so fast, so far along the straight's second segment.
  Car OnStraight(const Course& course, float along,
                 const ace::math::Vector3& velocity, float across = 0.5f) {
    CarState state = Car(course, 1.0f, 0, ace::game::FULL_POWER).State();
    state.place.along = along;
    state.place.across = across;
    state.pose.position = ace::game::PositionInWorld(course, state.place);
    state.velocity = velocity;
    state.thrust = 2.0f;
    return Car(state);
  }

  void Hit() {
    const Course course = ace::tests::StraightCourse();
    const ace::math::Vector3 velocity{.x = 20.0f, .z = 30.0f};
    // The same tick in the middle of the road, and against the wall.
    Car free = OnStraight(course, 0.5f, velocity);
    Car wall = OnStraight(course, 0.5f, velocity, 0.9f);
    free.Advance(course, {});
    wall.Advance(course, {});
    Near("a wall leaves of the speed along it", 0.9,
         wall.State().velocity.z / free.State().velocity.z, PHYSICS);
    Near("throws it back, units a tick", 2.0,
         free.State().velocity.x * 0.9f - wall.State().velocity.x, PHYSICS);
    Near("leaves of the thrust", 0.97,
         wall.State().thrust / free.State().thrust, PHYSICS);
    Near("and costs power", 0.6, free.State().power - wall.State().power,
         PHYSICS);

    // 30 units behind another car, which is slower.
    constexpr float LENGTH = 10'000.0f;
    Car car = OnStraight(course, 0.5f, {.z = 40.0f});
    const Car other = OnStraight(course, 0.5f + 30.0f / LENGTH, {.z = 27.0f});
    REQUIRE(car.PushedBy(course, other).has_value());
    Near("a bump leaves the cars apart, units", 40.0,
         Length(car.State().pose.position - other.State().pose.position),
         PHYSICS);
    Near("and the speed at 1.9 times the other's less ours", 27.0 * 1.9 - 40.0,
         car.State().velocity.z, PHYSICS);
    Near("and costs power", 0.6, ace::game::FULL_POWER - car.State().power,
         PHYSICS);
  }

  void Look() {
    struct View {
      Control control;
      std::string_view name;
      double distance;
      double angle;
    };
    constexpr std::array VIEWS{
        View{
            .control = Control::VIEW_1,
            .name = "F1",
            .distance = 75.0,
            .angle = 0.419,
        },
        View{
            .control = Control::VIEW_2,
            .name = "F2",
            .distance = 100.0,
            .angle = 0.488,
        },
        View{
            .control = Control::VIEW_3,
            .name = "F3",
            .distance = 150.0,
            .angle = 0.454,
        },
        View{
            .control = Control::VIEW_4,
            .name = "F4",
            .distance = 300.0,
            .angle = 0.523,
        },
    };
    const Course course = ace::tests::StraightCourse();
    const CarState car;
    for (const View& view : VIEWS) {
      ace::game::PlayersCamera camera(car);
      Controls controls;
      int ticks = 0;
      const auto tick = [&](const ControlSet& held) {
        controls.Advance(held);
        camera.Advance(course, car, controls, ticks);
        ++ticks;
        return Length(camera.Place().position);
      };
      const double before = tick({view.control});
      const double after = tick({});
      double distance = 0.0;
      for (int i = 0; i < 200; ++i) {
        distance = tick({});
      }
      const ace::math::Vector3& place = camera.Place().position;
      Near(std::format("{}: the camera's distance, units", view.name),
           view.distance, distance, CAMERA);
      Near(std::format("{}: its angle down, radians", view.name), view.angle,
           std::atan2(place.y, -place.z), CAMERA);
      if (view.control != Control::VIEW_2) {
        Near(std::format("{}: of the way to it in a tick", view.name), 0.1,
             (after - before) / (distance - before), CAMERA);
      }
    }
  }

  // A menu and the player's hands.
  struct Menu {
    MenuScreen screen;
    ace::game::SaveData save;
    Controls controls;

    std::optional<MenuScreen::Event> Tick(const ControlSet& held = {}) {
      controls.Advance(held);
      return screen.Advance(controls, {}, save);
    }

    void Wait(int ticks) {
      for (int i = 0; i < ticks; ++i) {
        Tick();
      }
    }

    // On to the next page, and until it listens.
    void GoOn() {
      constexpr int ENOUGH = 60;
      Tick({Control::BUTTON});
      Wait(ENOUGH);
    }

    // How many ticks go by until the menu says this.
    int Until(MenuScreen::Event wanted, const ControlSet& first = {}) {
      constexpr int LONGEST = 2000;
      for (int tick = 1; tick < LONGEST; ++tick) {
        if (Tick(tick == 1 ? first : ControlSet{}) == wanted) {
          return tick;
        }
      }
      return 0;
    }

    // The ticks from one turn of the carousel to the next, the key held.
    int Turn(const std::function<int()>& chosen) {
      std::vector<int> turns;
      int last = chosen();
      for (int tick = 0; turns.size() < 3 && tick < 100; ++tick) {
        Tick({Control::RIGHT});
        if (chosen() != last) {
          last = chosen();
          turns.push_back(tick);
        }
      }
      return turns.size() < 3 ? 0 : turns.at(2) - turns.at(1);
    }
  };

  // The title's first tick comes once the doors have begun to open.
  constexpr int BEFORE_TITLE = 19;
  constexpr int ENOUGH = 60;

  void Choose() {
    // The first tick of the title in which the button does something.
    int titleListens = 0;
    for (int wait = 0; titleListens == 0 && wait < 100; ++wait) {
      Menu menu;
      menu.Wait(BEFORE_TITLE + wait);
      menu.Tick({Control::BUTTON});
      menu.Wait(2);
      if (menu.screen.CurrentPage() == MenuScreen::Page::MODES) {
        titleListens = wait;
      }
    }
    Ticks("ticks until the title takes the button", 31, titleListens);

    Menu alone;
    alone.Wait(BEFORE_TITLE);
    Ticks("ticks the title waits, and closes", 304 + 61,
          alone.Until(MenuScreen::Event::ATTRACT));

    int listens = 0;
    for (int wait = 0; listens == 0 && wait < 100; ++wait) {
      Menu menu;
      menu.Wait(ENOUGH);
      menu.Tick({Control::BUTTON});
      menu.Wait(wait);
      menu.Tick({Control::RIGHT});
      menu.Wait(20);
      if (menu.screen.Chosen() != MenuScreen::Choice::RACING) {
        listens = wait;
      }
    }
    Ticks("ticks a new page takes no keys", 43, listens);

    Menu menu;
    menu.Wait(ENOUGH);
    menu.GoOn();
    Ticks("ticks from one mode to the next", 11,
          menu.Turn([&] { return static_cast<int>(menu.screen.Chosen()); }));
    while (menu.screen.Chosen() != MenuScreen::Choice::RACING) {
      menu.Tick({Control::RIGHT});
      menu.Wait(20);
    }
    menu.GoOn();
    Ticks("ticks from one machine to the next", 10,
          menu.Turn([&] { return menu.screen.Setup().machine; }));
    // Back to one that is open in a new save.
    while (menu.screen.Setup().machine != 0) {
      menu.Tick({Control::RIGHT});
      menu.Wait(20);
    }
    menu.GoOn();
    Ticks("ticks from the last choice to the race", 61,
          menu.Until(MenuScreen::Event::RACE, {Control::BUTTON}));
  }

  // How long a race stays in this phase, left alone from its start.
  int LengthOf(Phase phase, const Course& course, const RaceSetup& setup,
               const Replay& replay = {}) {
    constexpr int LONGEST = 10'000;
    RaceScreen race(course, setup, 1, replay);
    Controls controls;
    int length = 0;
    for (int tick = 0; tick < LONGEST; ++tick) {
      controls.Advance({});
      length += race.CurrentPhase() == phase ? 1 : 0;
      const auto event = race.Advance(course, controls);
      if (event == RaceScreen::Event::FINISHED ||
          event == RaceScreen::Event::FAILED) {
        break;
      }
    }
    return length;
  }

  void ScreenLengths() {
    const auto opening = [](int pressAt) {
      ace::game::OpeningScreen screen;
      return TicksUntilOver(
          [&](const Controls& c) { return screen.Advance(c); }, pressAt);
    };
    Ticks("the opening, ticks", 1382, opening(-1));
    Ticks("the opening's end once it is skipped", 210, opening(100) - 100);

    const Course ring = ace::tests::RingCourse();
    const auto demo = [&](int pressAt) {
      CourseDemoScreen screen(ring);
      return TicksUntilOver(
          [&](const Controls& c) { return screen.Advance(ring, c); }, pressAt);
    };
    Ticks("the course demo", 2063, demo(-1));
    Ticks("the course demo's close", 61, demo(500) - 500);
    std::map<CourseDemoScreen::Part, int> parts;
    CourseDemoScreen screen(ring);
    TicksUntilOver([&](const Controls& c) {
      const bool isOver = screen.Advance(ring, c);
      ++parts[screen.ShownPart()];
      return isOver;
    });
    using Part = CourseDemoScreen::Part;
    Ticks("its flight", 910, parts[Part::FLIGHT]);
    Ticks("its drive", 728, parts[Part::DRIVE]);
    Ticks("its sign", 182, parts[Part::SIGN]);
    Ticks("its tunnel", 243, parts[Part::TUNNEL]);

    Course course = ace::tests::StraightCourse();
    const Replay replay = ace::tests::DrivenOn(course);
    const RaceSetup watching{.mode = RaceMode::REPLAY};
    Ticks("the results of a replay, left alone", 457,
          LengthOf(Phase::RESULTS, course, watching, replay));
    Ticks("their close", 61,
          LengthOf(Phase::CLOSING, course, watching, replay));
    course.baseTime = 1.0;
    Ticks("the time-over screen", 334,
          LengthOf(Phase::FAILURE, course, {.mode = RaceMode::PRACTICE}));
  }

  // The courses whose races were recorded: 1-1 to 1-6 and 2-1.
  struct Recorded {
    int flyBy = 0;
    // The opponents' laps, in seconds.
    double fastest = 0.0;
    double slowest = 0.0;
  };
  constexpr std::array RECORDED{
      Recorded{.flyBy = 279, .fastest = 25.97, .slowest = 26.07},
      Recorded{.flyBy = 270, .fastest = 39.57, .slowest = 39.70},
      Recorded{.flyBy = 275, .fastest = 42.93, .slowest = 42.93},
      Recorded{.flyBy = 311, .fastest = 27.36, .slowest = 27.49},
      Recorded{.flyBy = 278, .fastest = 42.24, .slowest = 42.50},
      Recorded{.flyBy = 278, .fastest = 32.14, .slowest = 32.31},
      Recorded{.flyBy = 296, .fastest = 29.34, .slowest = 29.60},
  };

  // A race in which the player does nothing, until the time is over.
  void RaceAlone(const Course& course, CourseNumber number,
                 const Recorded& original) {
    constexpr double SECONDS_PER_TICK = 0.033;
    const std::string name =
        std::format("{}-{}: ", number.stage + 1, number.course + 1);
    RaceScreen race(course, {.mode = RaceMode::PRACTICE, .course = number}, 1);
    Controls controls;
    int flyBy = 0;
    while (race.IsFlyingBy() && flyBy < 1000) {
      controls.Advance({});
      static_cast<void>(race.Advance(course, controls));
      ++flyBy;
    }
    Ticks(name + "the fly-by, ticks", original.flyBy, flyBy);

    double fastest = std::numeric_limits<double>::max();
    double slowest = 0.0;
    std::array<int, ace::game::CARS> begun{};
    std::array<int, ace::game::CARS> laps{};
    for (int tick = 0; race.CurrentPhase() == Phase::RACE; ++tick) {
      for (std::size_t car = 1; car < laps.size(); ++car) {
        const int lap = race.Cars().at(car).State().lap;
        if (lap == laps.at(car)) {
          continue;
        }
        // Not the one it was on when the race started.
        if (laps.at(car) > 0 && begun.at(car) > 0) {
          const double seconds = (tick - begun.at(car)) * SECONDS_PER_TICK;
          fastest = std::min(fastest, seconds);
          slowest = std::max(slowest, seconds);
        }
        laps.at(car) = lap;
        begun.at(car) = tick;
      }
      controls.Advance({});
      static_cast<void>(race.Advance(course, controls));
    }
    Near(name + "the others' fastest lap, seconds", original.fastest, fastest,
         PHYSICS);
    Near(name + "their slowest", original.slowest, slowest, PHYSICS);
  }

  // One line of a table in a text file, by its columns' names.
  using Line = std::map<std::string, std::string>;

  std::vector<Line> ReadTable(const std::string& path) {
    std::ifstream file(ace::tests::LocalPath(path));
    const auto cells = [](const std::string& line) {
      std::vector<std::string> found;
      std::istringstream text(line);
      for (std::string cell; std::getline(text, cell, '\t');) {
        found.push_back(cell);
      }
      return found;
    };
    std::string line;
    std::getline(file, line);
    const std::vector<std::string> names = cells(line);
    std::vector<Line> lines;
    while (std::getline(file, line)) {
      const std::vector<std::string> values = cells(line);
      Line& row = lines.emplace_back();
      for (std::size_t i = 0; i < values.size(); ++i) {
        row.emplace(names.at(i), values.at(i));
      }
    }
    return lines;
  }

  // The player's car in a recording of a replay on 1-1, by race tick.
  std::map<int, Line> ReadTrace(const std::string& name, int machine) {
    const std::string folder = "analysis/phase2/feel/" + name;
    std::map<std::string, Line> ticks;
    for (const Line& tick : ReadTable(folder + "/ticks.tsv")) {
      ticks.emplace(tick.at("sample"), tick);
    }
    std::map<int, Line> cars;
    for (const Line& car : ReadTable(folder + "/cars.tsv")) {
      const Line& tick = ticks.at(car.at("sample"));
      if (car.at("car") == "0" &&
          car.at("machine") == std::to_string(machine) &&
          tick.at("state") == "500" && tick.at("race_mode") == "2" &&
          tick.at("race_sub") == "20" && tick.at("stage") == "0" &&
          tick.at("course") == "0" &&
          // Only in the middle of a tick: the recording reads the running
          // game from outside.
          car.at("since_hit") != "0") {
        cars.emplace(std::lround(std::stod(car.at("race_time")) / 0.033), car);
      }
    }
    return cars;
  }

  // Plays a replay we wrote for the original, next to what the original made
  // of it.
  void Replayed(const Course& course, const std::string& what,
                const std::string& script, const std::string& trace,
                int machine) {
    const std::vector<std::uint8_t> bytes = ace::tests::LocalFile(
        "analysis/phase2/feel/scripts/" + script + ".dat");
    const Replay replay = ace::assets::ReadReplay(
        std::string(bytes.begin(), bytes.end()), script);
    REQUIRE(replay.machine == machine);
    const std::map<int, Line> original = ReadTrace(trace, machine);
    RaceScreen race(course, {.mode = RaceMode::REPLAY, .machine = machine}, 1,
                    replay);
    Controls controls;
    double farthest = 0.0;
    double mostPower = 0.0;
    int compared = 0;
    const auto compare = [&] {
      const auto found = original.find(race.RaceTicks());
      if (race.IsFlyingBy() || found == original.end()) {
        return;
      }
      const CarState& car = race.PlayersCar().State();
      const auto its = [&](const std::string& column) {
        return std::stod(found->second.at(column));
      };
      farthest = std::max(farthest, std::hypot(car.pose.position.x - its("x"),
                                               car.pose.position.y - its("y"),
                                               car.pose.position.z - its("z")));
      mostPower = std::max(mostPower, std::abs(car.power - its("power")));
      ++compared;
    };
    while (race.IsFlyingBy() || race.CurrentPhase() == Phase::RACE) {
      controls.Advance({});
      static_cast<void>(race.Advance(course, controls));
      if (race.CurrentPhase() == Phase::RACE) {
        compare();
      }
    }
    CHECK(compared > 300);
    Within(std::format("{}, {} ticks: units apart", what, compared), farthest,
           0.1);
    Within(what + ": power apart", mostPower, 0.01);
  }

}  // namespace

TEST_CASE("driving feels as in the original", "[feel]") {
  Title("Driving");
  for (int machine = 0; machine < ace::game::MACHINES; ++machine) {
    Drive(machine);
    Start(machine);
  }
  Turn(-1.0f);
  Turn(1.0f);
  Hit();
}

TEST_CASE("the camera and the screens feel as in the original", "[feel]") {
  Title("The camera and the screens");
  Look();
  Choose();
  ScreenLengths();
}

TEST_CASE("the opponents race as in the original", "[feel]") {
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  Title("The opponents");
  for (std::size_t i = 0; i < RECORDED.size(); ++i) {
    RaceAlone(courses.at(i), CourseNumber::At(static_cast<int>(i)),
              RECORDED.at(i));
  }
}

TEST_CASE("replays written to measure go as in the original", "[feel]") {
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  Title("Replays on 1-1, next to the running original");
  Replayed(courses.front(), "straight, machine 0", "straight-m0", "s-m0", 0);
  Replayed(courses.front(), "straight, machine 7", "straight-m7", "s-m7", 7);
  Replayed(courses.front(), "turning, machine 0", "turn-m0", "s-turn", 0);
}
