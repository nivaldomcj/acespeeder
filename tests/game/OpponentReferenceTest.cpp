// The cars that drive themselves, the grid and whole races of eight next to
// the original's own, down to the last bit (OriginalCars.hpp says where
// they come from), and the opponents' laps next to the measured ones.
#include "OriginalCars.hpp"
#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "assets/ReplayFile.hpp"
#include "game/Grid.hpp"
#include "game/RaceScreen.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <vector>

using ace::game::Car;
using ace::game::CARS;
using ace::game::CarState;
using ace::game::Control;
using ace::game::Controls;
using ace::game::ControlSet;
using ace::game::Course;
using ace::game::CourseNumber;
using ace::game::RaceClock;
using ace::game::RaceMode;
using ace::game::RaceScreen;
using ace::game::Replay;
using ace::tests::OriginalFile;
using ace::tests::OriginalHash;

namespace {

  constexpr float FULL_POWER = ace::game::FULL_POWER;

  // Where two lists of cars first differ, or an empty text.
  std::string FirstDifference(const std::vector<Car>& cars,
                              const std::vector<std::uint64_t>& hashes) {
    for (std::size_t car = 0; car < cars.size(); ++car) {
      if (OriginalHash(cars.at(car).State()) != hashes.at(car)) {
        return std::format("car {}", car);
      }
    }
    return {};
  }

  std::vector<std::uint64_t> Hashes(OriginalFile& file) {
    std::vector<std::uint64_t> hashes;
    hashes.reserve(CARS);
    for (int car = 0; car < CARS; ++car) {
      hashes.push_back(file.Hash());
    }
    return hashes;
  }

  std::vector<CarState> Cars(OriginalFile& file) {
    std::vector<CarState> cars;
    cars.reserve(CARS);
    for (int car = 0; car < CARS; ++car) {
      cars.push_back(file.Car().state);
    }
    return cars;
  }

  bool AreSame(const std::vector<Car>& cars,
               const std::vector<CarState>& theirs) {
    for (std::size_t car = 0; car < cars.size(); ++car) {
      if (cars.at(car).State() != theirs.at(car)) {
        return false;
      }
    }
    return true;
  }

  // The cars as the emulator writes them: in the tick of the finish it has
  // run the cars, but not the race's code that hands the player's back.
  std::vector<Car> BeforeTheFinish(const RaceScreen& screen, int machine) {
    std::vector<Car> cars = screen.Cars();
    if (screen.CurrentPhase() == RaceScreen::Phase::RESULTS) {
      CarState player = cars.front().State();
      player.machine = machine;
      player.drivesItself = false;
      cars.front() = Car(player);
    }
    return cars;
  }

  ControlSet Held(const ace::game::CarInput& input) {
    ControlSet held;
    if (input.button) {
      held.Add(Control::BUTTON);
    }
    if (input.left) {
      held.Add(Control::LEFT);
    }
    if (input.right) {
      held.Add(Control::RIGHT);
    }
    return held;
  }

}  // namespace

TEST_CASE("every course's grid is the original's") {
  OriginalFile file("grid.bin");
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  int count = 0;
  for (; !file.IsAtEnd(); ++count) {
    const int index = file.Int();
    const std::vector<CarState> theirs = Cars(file);
    const Course& course = courses.at(static_cast<std::size_t>(index));
    // The emulator puts the player's power at full.
    const std::vector<Car> cars = ace::game::LineUp(course, FULL_POWER);
    INFO("course " << index);
    REQUIRE(cars.size() == CARS);
    CHECK(AreSame(cars, theirs));
  }
  CHECK(count == ace::game::COURSES);
}

TEST_CASE("in the recorded bumps all eight cars go as the original's") {
  // The ticks of the recordings in which another car bumped the player's:
  // all eight move, then the others push the player's in turn.
  OriginalFile file("bumps.bin");
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  int count = 0;
  int different = 0;
  for (; !file.IsAtEnd(); ++count) {
    const int index = file.Int();
    const ace::game::CarInput input = file.Input();
    file.Float();
    const std::vector<CarState> before = Cars(file);
    const std::vector<CarState> after = Cars(file);
    const Course& course = courses.at(static_cast<std::size_t>(index));
    std::vector<Car> cars(before.begin(), before.end());
    for (Car& car : cars) {
      car.Advance(course, input);
    }
    int bumps = 0;
    for (std::size_t car = 1; car < cars.size(); ++car) {
      bumps += cars.front().PushedBy(course, cars.at(car)) ? 1 : 0;
    }
    CHECK(bumps > 0);
    different += AreSame(cars, after) ? 0 : 1;
  }
  CHECK(count == 15);
  CHECK(different == 0);
}

TEST_CASE("the shipped replays race all eight cars as the original does") {
  // From the grid through the fly-by to the finish, with the bumps.
  OriginalFile file("fleet.bin");
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  const auto replays = ace::tests::GameFiles(".dat");
  int races = 0;
  int bumps = 0;
  int shortestFlyBy = 1000;
  int longestFlyBy = 0;
  for (; !file.IsAtEnd(); ++races) {
    const int index = file.Int();
    const int machine = file.Int();
    const int flyBy = file.Int();
    const int raceTicks = file.Int();
    const CourseNumber number = CourseNumber::At(index);
    const std::string name =
        std::format("replay_{}_{}.dat", number.stage + 1, number.course + 1);
    const auto& bytes = replays.at(name);
    const Replay replay =
        ace::assets::ReadReplay(std::string(bytes.begin(), bytes.end()), name);
    const Course& course = courses.at(static_cast<std::size_t>(index));
    INFO(name);
    REQUIRE(machine == replay.machine);
    RaceScreen screen(course,
                      {
                          .mode = RaceMode::PRACTICE,
                          .course = number,
                          .machine = machine,
                          .power = FULL_POWER,
                      },
                      1);
    Controls controls;
    std::string first;
    // The original's last tick of the fly-by is before the flying start.
    for (int tick = 0; tick < flyBy; ++tick) {
      controls.Advance({});
      CHECK(!screen.Advance(course, controls).has_value());
      const std::vector<std::uint64_t> hashes = Hashes(file);
      if (tick + 1 < flyBy && first.empty()) {
        first = FirstDifference(screen.Cars(), hashes);
        if (!first.empty()) {
          first += std::format(", fly-by tick {}", tick);
        }
      }
    }
    CHECK(first.empty());
    CHECK(!screen.IsFlyingBy());
    CHECK(AreSame(screen.Cars(), Cars(file)));
    shortestFlyBy = std::min(shortestFlyBy, flyBy);
    longestFlyBy = std::max(longestFlyBy, flyBy);

    int differentPlaces = 0;
    for (int tick = 0; tick < raceTicks; ++tick) {
      REQUIRE(screen.CurrentPhase() == RaceScreen::Phase::RACE);
      controls.Advance(Held(replay.ticks.at(static_cast<std::size_t>(tick))));
      CHECK(!screen.Advance(course, controls).has_value());
      bumps += static_cast<int>(screen.Bumps().size());
      const std::vector<std::uint64_t> hashes = Hashes(file);
      const int place = file.Int();
      const std::vector<Car> cars = BeforeTheFinish(screen, machine);
      if (first.empty()) {
        first = FirstDifference(cars, hashes);
        if (!first.empty()) {
          first += std::format(", race tick {}", tick);
        }
      }
      differentPlaces += screen.PlaceInRace(course) == place ? 0 : 1;
    }
    CHECK(first == std::string());
    CHECK(differentPlaces == 0);
    CHECK(AreSame(BeforeTheFinish(screen, machine), Cars(file)));
    // The race hands the car back.
    CHECK(screen.PlayersCar().State().drivesItself);
    // On the very last tick of the replay.
    CHECK(screen.CurrentPhase() == RaceScreen::Phase::RESULTS);
    CHECK(static_cast<std::size_t>(raceTicks) == replay.ticks.size());
    // The clock as the file has it, the last tick not counted, and the
    // laps add up to it.
    const RaceClock& clock = screen.Clock();
    CHECK(std::format("{:.6f}", clock.Time()) ==
          std::format("{:.6f}", replay.seconds));
    double laps = 0.0;
    for (int lap = 1; lap <= course.laps; ++lap) {
      CHECK(clock.LapTime(lap) > 0.0);
      CHECK(screen.BestLap() <= clock.LapTime(lap));
      laps += clock.LapTime(lap);
    }
    CHECK(std::abs(laps - clock.Time()) < 1.0e-9);
    CHECK(screen.BestLap() < clock.Time());
    CHECK(screen.FinishingPlace() == screen.PlaceInRace(course));
  }
  CHECK(races == ace::game::COURSES);
  // 84 of them.
  CHECK(bumps > 50);
  // How long the fly-by lasts (docs/original.md, Feel: Race start).
  CHECK(shortestFlyBy >= 260);
  CHECK(longestFlyBy <= 315);
}

TEST_CASE("alone, a car that drives itself laps as the opponents did") {
  // Course and the laps traced in the original, in seconds (docs/original.md,
  // Feel: Opponents), within 2 %.
  struct Laps {
    int course = 0;
    double fastest = 0.0;
    double slowest = 0.0;
  };
  constexpr std::array TRACED{
      Laps{.course = 0, .fastest = 25.97, .slowest = 26.07},
      Laps{.course = 1, .fastest = 39.57, .slowest = 39.70},
      Laps{.course = 2, .fastest = 42.93, .slowest = 42.93},
      Laps{.course = 3, .fastest = 27.36, .slowest = 27.49},
      Laps{.course = 4, .fastest = 42.24, .slowest = 42.50},
      Laps{.course = 5, .fastest = 32.14, .slowest = 32.31},
      Laps{.course = 6, .fastest = 29.34, .slowest = 29.60},
  };
  constexpr double TOLERANCE = 0.02;
  constexpr double SECONDS_PER_TICK = 0.033;
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  for (const Laps& traced : TRACED) {
    const Course& course = courses.at(static_cast<std::size_t>(traced.course));
    // The first opponent on the grid, alone. Its first lap starts at rest;
    // the next two are timed.
    Car car = ace::game::LineUp(course, FULL_POWER).at(1);
    std::vector<int> crossings;
    for (int tick = 0; crossings.size() < 3; ++tick) {
      REQUIRE(tick < 10'000);
      const int lap = car.State().lap;
      car.Advance(course, {});
      if (car.State().lap > lap) {
        crossings.push_back(tick);
      }
    }
    for (std::size_t lap = 1; lap < crossings.size(); ++lap) {
      const double seconds =
          (crossings.at(lap) - crossings.at(lap - 1)) * SECONDS_PER_TICK;
      INFO("course " << traced.course << ", lap " << lap << ": " << seconds);
      CHECK(seconds > traced.fastest * (1.0 - TOLERANCE));
      CHECK(seconds < traced.slowest * (1.0 + TOLERANCE));
    }
  }
}
