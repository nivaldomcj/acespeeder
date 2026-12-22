// The car next to the original's own, tick by tick. Both are compared down
// to the last bit: then the original's replays play right to their end. If
// a change breaks that on purpose, the comparison needs a tolerance.
#include "Differences.hpp"
#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "assets/player/ReplayFile.hpp"
#include "game/OriginalCars.hpp"
#include "game/car/Car.hpp"
#include "game/car/CarLook.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <vector>

using ace::game::Car;
using ace::game::CarInput;
using ace::game::CarLook;
using ace::game::CarState;
using ace::game::Course;
using ace::game::CourseNumber;
using ace::game::Replay;
using ace::tests::Apart;
using ace::tests::OriginalCar;
using ace::tests::OriginalFile;
using ace::tests::Worst;

namespace {

  // One tick of the original's car.
  struct Pair {
    enum class Kind : std::uint8_t { TICK, FALL, LAUNCH };

    int course = 0;
    Kind kind = Kind::TICK;
    CarInput input;
    float screenTime = 0.0f;
    OriginalCar before;
    OriginalCar after;

    explicit Pair(OriginalFile& file)
        : course(file.Int()),
          kind(static_cast<Kind>(file.Int())),
          input(file.Input()),
          screenTime(file.Float()),
          before(file.Car()),
          after(file.Car()) {}
  };

  CarState OneTickOn(const Course& course, const Pair& pair) {
    Car car(pair.before.state);
    switch (pair.kind) {
      case Pair::Kind::TICK:
        car.Advance(course, pair.input);
        break;
      case Pair::Kind::FALL:
        car.Fall();
        break;
      case Pair::Kind::LAUNCH:
        car.Launch(course);
        break;
    }
    return car.State();
  }

}  // namespace

TEST_CASE("in every tick the car goes where the original's does") {
  // Recordings of the original, and its code in an emulator with the car
  // thrown about, so that it hits, flies and falls on every kind of road.
  const std::string name = GENERATE("recorded.bin", "emulated.bin");
  OriginalFile file(name);
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  int count = 0;
  int different = 0;
  std::string first;
  for (; !file.IsAtEnd(); ++count) {
    Pair pair(file);
    if (pair.kind == Pair::Kind::FALL) {
      // The original notes its explosion there.
      pair.after.state.zone = pair.before.state.zone;
    }
    const Course& course = courses.at(static_cast<std::size_t>(pair.course));
    if (OneTickOn(course, pair) != pair.after.state) {
      ++different;
      if (first.empty()) {
        first = std::format("pair {}, course {}", count, pair.course);
      }
    }
  }
  INFO(name << ", first: " << first);
  CHECK(count > 30'000);
  CHECK(different == 0);
}

TEST_CASE("the machine and its shadow are drawn where the original's are") {
  const std::string name = GENERATE("recorded.bin", "emulated.bin");
  OriginalFile file(name);
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  int ticks = 0;
  int unmoved = 0;
  int shadows = 0;
  int otherShadows = 0;
  float farthest = 0.0f;
  float mostTurned = 0.0f;
  while (!file.IsAtEnd()) {
    const Pair pair(file);
    if (pair.kind != Pair::Kind::TICK) {
      continue;
    }
    ++ticks;
    const Course& course = courses.at(static_cast<std::size_t>(pair.course));
    const OriginalCar& its = pair.after;
    const CarLook::Poses poses =
        CarLook::PosesOf(course, its.state, pair.screenTime, {});
    if (its.state.drivesItself &&
        its.drawn.position == its.state.pose.position) {
      // In a tick whose push has no part along the world's z axis, the
      // original draws the machine right on its place, a slip the port
      // doesn't copy (CarLook.cpp). Cars that drive themselves meet it on
      // roads that run exactly along the x axis; in these files the others
      // never do.
      ++unmoved;
    } else {
      farthest = Worst({
          farthest,
          Length(poses.machine.position - its.drawn.position),
      });
    }
    mostTurned = Worst({
        mostTurned,
        Apart(poses.machine.orientation, its.drawn.orientation),
    });
    if (poses.shadow.has_value() != its.hasShadow) {
      ++otherShadows;
    } else if (its.hasShadow) {
      ++shadows;
      farthest = Worst({
          farthest,
          Length(poses.shadow->position - its.shadow.position),
      });
      mostTurned = Worst({
          mostTurned,
          // The original draws it by these two and leaves the third wrong.
          Length(poses.shadow->orientation.up - its.shadow.orientation.up),
          Length(poses.shadow->orientation.forward -
                 its.shadow.orientation.forward),
      });
    }
  }
  INFO(name << ", farthest " << farthest << ", most turned " << mostTurned
            << ", drawn on its place " << unmoved << " of " << ticks);
  CHECK(unmoved < ticks / 20);
  CHECK(farthest < 0.01f);
  CHECK(mostTurned < 0.00001f);
  CHECK(shadows > 10'000);
  CHECK(otherShadows == 0);
}

TEST_CASE("the shipped replays drive the car the way the original does") {
  // Without the other cars: where a replay bumps into one, what follows goes
  // another way than in the game, but the same way as in the original.
  OriginalFile file("races.bin");
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  const auto replays = ace::tests::GameFiles(".dat");
  int races = 0;
  int finished = 0;
  for (; !file.IsAtEnd(); ++races) {
    const int index = file.Int();
    const int ticks = file.Int();
    const CourseNumber number = CourseNumber::At(index);
    const std::string name =
        std::format("replay_{}_{}.dat", number.stage + 1, number.course + 1);
    const auto& bytes = replays.at(name);
    const Replay replay =
        ace::assets::ReadReplay(std::string(bytes.begin(), bytes.end()), name);
    const Course& course = courses.at(static_cast<std::size_t>(index));
    Car car(file.Car().state);
    int firstDifferent = ticks;
    for (int tick = 0; tick < ticks; ++tick) {
      car.Advance(course, replay.ticks.at(static_cast<std::size_t>(tick)));
      if (car.State() != file.Car().state) {
        firstDifferent = std::min(firstDifferent, tick);
      }
    }
    INFO(name);
    CHECK(firstDifferent == ticks);
    // On the very last tick of the replay.
    if (car.State().lap > course.laps) {
      CHECK(static_cast<std::size_t>(ticks) == replay.ticks.size());
      ++finished;
    }
  }
  CHECK(races == 36);
  // The others bumped into an opponent.
  CHECK(finished == 15);
}
