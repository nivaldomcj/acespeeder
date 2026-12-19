// The cars that drive themselves, the grid and whole races of eight next to
// the original's own, down to the last bit (OriginalCars.hpp says where
// they come from), and the opponents' laps next to the measured ones.
#include "OriginalCars.hpp"
#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "assets/Files.hpp"
#include "assets/ReplayFile.hpp"
#include "assets/ReplayFolders.hpp"
#include "game/Grid.hpp"
#include "game/RaceScreen.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <string_view>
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

  // Those that ReplayTest.cpp writes, by name.
  std::map<std::string, std::vector<std::uint8_t>> OurReplays() {
    std::map<std::string, std::vector<std::uint8_t>> files;
    const auto folder = ace::tests::LocalPath("analysis/phase2/car/port");
    for (const auto& file : std::filesystem::directory_iterator(folder)) {
      files.emplace(file.path().filename().string(),
                    ace::assets::ReadFile(file.path()));
    }
    return files;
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

  // The clock as the file has it, the last tick not counted, and the laps
  // add up to it.
  void CheckClock(const RaceScreen& screen, const Course& course,
                  const Replay& replay) {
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
  }

  // The eight cars of a race next to the original's, until they differ.
  class Comparison {
  public:
    void Check(const std::vector<Car>& cars, OriginalFile& file,
               std::string_view phase, int tick) {
      const std::vector<std::uint64_t> hashes = Hashes(file);
      if (!first.empty()) {
        return;
      }
      first = FirstDifference(cars, hashes);
      if (!first.empty()) {
        first += std::format(", {} tick {}", phase, tick);
      }
    }

    [[nodiscard]] const std::string& First() const {
      return first;
    }

  private:
    std::string first;
  };

  // What the races of a file had in them.
  struct Seen {
    int bumps = 0;
    int shortestFlyBy = 1000;
    int longestFlyBy = 0;
  };

  // From the grid to the flying start.
  void CompareFlyBy(RaceScreen& screen, const Course& course,
                    OriginalFile& file, int ticks) {
    Controls controls;
    Comparison comparison;
    for (int tick = 0; tick < ticks; ++tick) {
      controls.Advance({});
      CHECK(!screen.Advance(course, controls).has_value());
      if (tick + 1 < ticks) {
        comparison.Check(screen.Cars(), file, "fly-by", tick);
      } else {
        // The original's last tick of the fly-by is before the flying start.
        Hashes(file);
      }
    }
    CHECK(comparison.First() == std::string());
    CHECK(!screen.IsFlyingBy());
    CHECK(AreSame(screen.Cars(), Cars(file)));
  }

  // From the flying start to the finish, with the bumps, whose number it
  // returns. The replay's keys drive the car, or the screen plays them back.
  int CompareRace(RaceScreen& screen, const Course& course, OriginalFile& file,
                  const Replay& replay, RaceMode mode) {
    Controls controls;
    Comparison comparison;
    int bumps = 0;
    int differentPlaces = 0;
    int tick = 0;
    for (const ace::game::CarInput& input : replay.ticks) {
      REQUIRE(screen.CurrentPhase() == RaceScreen::Phase::RACE);
      // Whatever the player holds during a replay changes nothing.
      controls.Advance(mode == RaceMode::REPLAY ? ControlSet{Control::LEFT}
                                                : Held(input));
      CHECK(!screen.Advance(course, controls).has_value());
      bumps += static_cast<int>(screen.Bumps().size());
      comparison.Check(BeforeTheFinish(screen, replay.machine), file, "race",
                       tick);
      differentPlaces += screen.PlaceInRace(course) == file.Int() ? 0 : 1;
      ++tick;
    }
    CHECK(comparison.First() == std::string());
    CHECK(differentPlaces == 0);
    CHECK(AreSame(BeforeTheFinish(screen, replay.machine), Cars(file)));
    return bumps;
  }

  // Runs the race of every course and compares all eight cars, tick by tick,
  // with what the original's own code made of the same replay.
  Seen RaceAll(std::string_view reference,
               const std::map<std::string, std::vector<std::uint8_t>>& replays,
               RaceMode mode) {
    OriginalFile file(reference);
    const std::vector<Course> courses = ace::tests::PlayerCourses();
    Seen seen;
    int races = 0;
    for (; !file.IsAtEnd(); ++races) {
      const CourseNumber number = CourseNumber::At(file.Int());
      const int machine = file.Int();
      const int flyBy = file.Int();
      const int raceTicks = file.Int();
      const std::string name = ace::assets::ReplayFolders::NameOf(number);
      const auto& bytes = replays.at(name);
      const std::string text(bytes.begin(), bytes.end());
      const Replay replay = ace::assets::ReadReplay(text, name);
      const Course& course =
          courses.at(static_cast<std::size_t>(number.Index()));
      INFO(name);
      REQUIRE(machine == replay.machine);
      // The original finishes on the very last tick of the replay.
      REQUIRE(static_cast<std::size_t>(raceTicks) == replay.ticks.size());
      RaceScreen screen(course,
                        {
                            .mode = mode,
                            .course = number,
                            .machine = machine,
                            .power = FULL_POWER,
                        },
                        1, mode == RaceMode::REPLAY ? replay : Replay{});
      CompareFlyBy(screen, course, file, flyBy);
      seen.shortestFlyBy = std::min(seen.shortestFlyBy, flyBy);
      seen.longestFlyBy = std::max(seen.longestFlyBy, flyBy);
      seen.bumps += CompareRace(screen, course, file, replay, mode);
      // So does the port, and hands the car back.
      CHECK(screen.CurrentPhase() == RaceScreen::Phase::RESULTS);
      CHECK(screen.PlayersCar().State().drivesItself);
      CheckClock(screen, course, replay);
      CHECK(screen.FinishingPlace() == screen.PlaceInRace(course));
      // The race recorded as it was driven is the same file again.
      CHECK(ace::assets::WriteReplay(screen.RaceReplay()) == text);
    }
    CHECK(races == ace::game::COURSES);
    return seen;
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

TEST_CASE("the shipped replays play back as in the original") {
  const Seen seen =
      RaceAll("fleet.bin", ace::tests::GameFiles(".dat"), RaceMode::REPLAY);
  // 84 of them.
  CHECK(seen.bumps > 50);
  // How long the fly-by lasts (docs/original.md, Feel: Race start).
  CHECK(seen.shortestFlyBy >= 260);
  CHECK(seen.longestFlyBy <= 315);
}

TEST_CASE("races driven with the shipped replays' keys go as the original's") {
  const Seen seen =
      RaceAll("fleet.bin", ace::tests::GameFiles(".dat"), RaceMode::PRACTICE);
  CHECK(seen.bumps > 50);
}

TEST_CASE("our own replays play back as in the original") {
  RaceAll("port.bin", OurReplays(), RaceMode::REPLAY);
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
