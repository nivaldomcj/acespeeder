#include "PlayerCourses.hpp"
#include "game/course/RaceSetup.hpp"
#include "game/player/SaveData.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>
#include <cstddef>
#include <set>
#include <vector>

using ace::game::CourseNumber;
using ace::game::COURSES_PER_STAGE;
using ace::game::MACHINES;
using ace::game::NO_TIME;
using ace::game::ParOf;
using ace::game::Rank;
using ace::game::RankStage;
using ace::game::SaveData;
using ace::game::STAGES;

namespace {

  // Six equal times that add up to so many times the stage's par.
  std::array<float, COURSES_PER_STAGE> TimesFor(int stage, double ofPar) {
    std::array<float, COURSES_PER_STAGE> times{};
    times.fill(static_cast<float>(ParOf(stage) * ofPar / COURSES_PER_STAGE));
    return times;
  }

  // Two retries and full power: neither better nor worse.
  Rank RankOf(double ofPar, int retries = 2, float power = 100.0f) {
    return RankStage(0, TimesFor(0, ofPar), retries, power);
  }

}  // namespace

TEST_CASE("a stage's rank goes down a step every twelfth past its par") {
  CHECK(RankOf(0.9) == Rank::A);
  CHECK(RankOf(0.999) == Rank::A);
  // On the mark itself it is the next one.
  CHECK(RankOf(1.0) == Rank::B);
  CHECK(RankOf(1.08) == Rank::B);
  CHECK(RankOf(1.09) == Rank::C);
  CHECK(RankOf(1.2) == Rank::D);
  CHECK(RankOf(1.3) == Rank::E);
  CHECK(RankOf(1.4) == Rank::F);
  // Past every mark: F, with or without spare retries and power (the
  // original keeps the last run's rank there).
  CHECK(RankOf(1.45) == Rank::F);
  CHECK(RankOf(1.45, 5, 100.0f) == Rank::F);
}

TEST_CASE("retries and power left make the rank one better or one worse") {
  // Over 400 for retries x 100 + power, which is at most 100.
  CHECK(RankOf(1.05, 4, 0.5f) == Rank::A);
  CHECK(RankOf(1.05, 4, 0.0f) == Rank::B);
  CHECK(RankOf(1.05, 3, 100.0f) == Rank::B);
  CHECK(RankOf(1.05, 5, 100.0f) == Rank::A);
  // Under 200.
  CHECK(RankOf(1.05, 1, 99.5f) == Rank::C);
  CHECK(RankOf(1.05, 1, 100.0f) == Rank::B);
  CHECK(RankOf(1.05, 2, 0.0f) == Rank::B);
  CHECK(RankOf(1.05, 0, 100.0f) == Rank::C);
  // Never past A or F.
  CHECK(RankOf(0.5, 5, 100.0f) == Rank::A);
  CHECK(RankOf(1.4, 0, 10.0f) == Rank::F);
}

TEST_CASE("each stage's par is the sum of its courses' base times") {
  const std::vector<ace::game::Course> courses = ace::tests::PlayerCourses();
  for (int stage = 0; stage < STAGES; ++stage) {
    double sum = 0.0;
    for (int course = 0; course < COURSES_PER_STAGE; ++course) {
      sum += courses
                 .at(static_cast<std::size_t>(
                     CourseNumber{.stage = stage, .course = course}.Index()))
                 .baseTime;
    }
    CHECK(sum == ParOf(stage));
  }
}

TEST_CASE("the remix's pars are its courses' whole time limits") {
  // Half as much again as the base times, as each race allows: who finishes a
  // stage there is under its par.
  const std::vector<ace::game::Course> courses = ace::tests::AllCourses();
  for (int stage = STAGES; stage < ace::game::ALL_STAGES; ++stage) {
    double sum = 0.0;
    for (int course = 0; course < 4; ++course) {
      sum += courses
                 .at(static_cast<std::size_t>(
                     CourseNumber{.stage = stage, .course = course}.Index()))
                 .baseTime;
    }
    CHECK_THAT(sum * 1.5, Catch::Matchers::WithinAbs(ParOf(stage), 0.001));
  }
}

TEST_CASE("a stage of the remix is ranked by its four courses") {
  std::array<float, COURSES_PER_STAGE> times{};
  // The two it doesn't have keep what a new stage starts with.
  times.fill(static_cast<float>(NO_TIME));
  const auto rankOf = [&times](double seconds) {
    for (std::size_t course = 0; course < 4; ++course) {
      times.at(course) = static_cast<float>(seconds / 4);
    }
    return RankStage(6, times, 2, 100.0f);
  };
  CHECK(rankOf(646.0) == Rank::A);
  CHECK(rankOf(648.0) == Rank::B);
}

TEST_CASE("the remix's stages open one by one, after the original's last") {
  SaveData save;
  for (int stage = 0; stage < STAGES - 1; ++stage) {
    save.Keep(stage, Rank::A);
  }
  CHECK(!save.IsOpen(6));
  save.Keep(5, Rank::F);
  CHECK(save.IsOpen(6));
  CHECK(!save.IsOpen(7));
  save.Keep(6, Rank::B);
  CHECK(save.IsOpen(7));
  CHECK(!save.IsOpen(8));
  // Its courses have records of their own.
  save.Keep({.stage = 6, .course = 3}, 100.0, 30.0);
  CHECK(save.RecordOf({.stage = 6, .course = 3}).lap == 30.0);
  CHECK(save.RecordOf({.stage = 7}).lap == NO_TIME);
}

TEST_CASE("a finished stage of the remix stays open without the original's") {
  // As when savedata.dat is lost, or the remix's own save is brought along.
  SaveData save;
  save.Keep(6, Rank::B);
  save.Keep(7, Rank::B);
  CHECK(save.IsOpen(6));
  CHECK(save.IsOpen(7));
  CHECK(save.IsOpen(8));
  // The original's go by the stage before alone.
  save.Keep(3, Rank::A);
  CHECK(!save.IsOpen(3));
}

TEST_CASE("a new save has no times and no ranks, and only stage 1 open") {
  const SaveData save;
  CHECK(save.RecordOf({.stage = 5, .course = 5}).raceTime == NO_TIME);
  CHECK(save.RecordOf({}).lap == NO_TIME);
  CHECK(save.IsOpen(0));
  for (int stage = 1; stage < ace::game::ALL_STAGES; ++stage) {
    CHECK(!save.IsOpen(stage));
  }
}

TEST_CASE("a new save has the first four machines") {
  const SaveData save;
  for (int machine = 0; machine < MACHINES; ++machine) {
    CHECK(save.HasMachine(machine) == (machine < 4));
  }
}

TEST_CASE("each of the first four stages opens a machine with its rank") {
  const int stage =
      GENERATE(Catch::Generators::range(0, ace::game::ALL_STAGES));
  // Alone, whatever the stages before it have.
  SaveData save;
  save.Keep(stage, Rank::F);
  for (int machine = 0; machine < MACHINES; ++machine) {
    CAPTURE(stage, machine);
    CHECK(save.HasMachine(machine) == (machine < 4 || machine == 4 + stage));
  }
}

TEST_CASE("the save keeps only the better times and ranks") {
  SaveData save;
  const CourseNumber course{.stage = 2, .course = 3};
  save.Keep(course, 80.0, 20.0);
  save.Keep(course, 82.0, 19.0);
  CHECK(save.RecordOf(course).raceTime == 80.0);
  CHECK(save.RecordOf(course).lap == 19.0);
  // No other course.
  CHECK(save.RecordOf({.stage = 2, .course = 2}).raceTime == NO_TIME);
  save.Keep(2, Rank::D);
  save.Keep(2, Rank::E);
  CHECK(save.bestRanks.at(2) == Rank::D);
  save.Keep(2, Rank::B);
  CHECK(save.bestRanks.at(2) == Rank::B);
  // A rank opens the next stage only.
  CHECK(save.IsOpen(3));
  CHECK(!save.IsOpen(2));
}

TEST_CASE(
    "the graphics option takes away the sky, the objects and the lights") {
  using ace::game::Detail;
  const auto detail = [](int graphics) {
    return DetailOf(ace::game::Graphics{.surroundings = graphics});
  };
  CHECK(detail(0) == Detail{});
  CHECK(detail(1) == Detail{.lights = false});
  CHECK(detail(2) == Detail{.objects = false});
  CHECK(detail(3) == Detail{.sky = false});
  CHECK(detail(4) == Detail{.objects = false, .lights = false});
  CHECK(detail(5) == Detail{.sky = false, .lights = false});
  CHECK(detail(6) == Detail{.sky = false, .objects = false});
  CHECK(detail(7) == Detail{.sky = false, .objects = false, .lights = false});
  // The glow goes by itself.
  CHECK(DetailOf(ace::game::Graphics{.glow = false}) == Detail{.glow = false});
  // So does each part of our look.
  CHECK(DetailOf(ace::game::Graphics{.skyLight = false}) ==
        Detail{.skyLight = false});
  CHECK(DetailOf(ace::game::Graphics{.reflections = false}) ==
        Detail{.reflections = false});
  CHECK(DetailOf(ace::game::Graphics{.shadows = ace::game::Shadows::SOFT}) ==
        Detail{.shadows = ace::game::Shadows::SOFT});
  using ace::game::SpeedEffects;
  CHECK(DetailOf(ace::game::Graphics{.speedEffects = SpeedEffects::STRONG}) ==
        Detail{.speedEffects = SpeedEffects::STRONG});
  CHECK(DetailOf(ace::game::Graphics{.damageSmoke = false}) ==
        Detail{.damageSmoke = false});
}

TEST_CASE("each way to draw the surroundings has the original's number") {
  std::set<int> found;
  for (int graphics = 0; graphics < ace::game::Graphics::SURROUNDINGS;
       ++graphics) {
    const auto detail = DetailOf(ace::game::Graphics{.surroundings = graphics});
    CHECK(ace::game::SurroundingsWith(detail.sky, detail.objects,
                                      detail.lights) == graphics);
    found.insert(graphics);
  }
  CHECK(found.size() == 8);
}

TEST_CASE("the original is finished once each of its stages has a rank") {
  SaveData save;
  CHECK(!save.HasFinishedOriginal());
  for (int stage = 0; stage < STAGES; ++stage) {
    CHECK(!save.HasFinishedOriginal());
    save.Keep(stage, Rank::F);
  }
  CHECK(save.HasFinishedOriginal());
  // The remix's ranks count for nothing in it.
  SaveData remix;
  for (int stage = STAGES; stage < ace::game::ALL_STAGES; ++stage) {
    remix.Keep(stage, Rank::A);
  }
  CHECK(!remix.HasFinishedOriginal());
}
