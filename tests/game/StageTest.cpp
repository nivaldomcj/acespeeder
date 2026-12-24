// Whole stages of the real game, from the menu to the closing, as the app
// plays them: with its courses, the time limits and a save in files. Only
// the player is made up.
#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "assets/files/DataError.hpp"
#include "assets/player/SaveFiles.hpp"
#include "game/Game.hpp"
#include "game/GamePlayer.hpp"
#include "game/Scout.hpp"

#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <filesystem>
#include <utility>
#include <variant>
#include <vector>

using ace::game::ClosingScreen;
using ace::game::Control;
using ace::game::ControlSet;
using ace::game::Course;
using ace::game::CourseNumber;
using ace::game::Game;
using ace::game::RaceMode;
using ace::game::RaceScreen;
using ace::game::Rank;
using ace::game::SaveData;
using ace::tests::Scout;
using Choice = ace::game::MenuScreen::Choice;

namespace {

  // Where the app keeps the save, in this folder. Whatever goes wrong with it
  // fails the test.
  class Saves {
  public:
    Saves(const std::filesystem::path& folder, int stages)
        : files(folder, stages > ace::game::STAGES), stages(stages) {}

    [[nodiscard]] SaveData Load() {
      return files.Load(Fail);
    }

    void Store(const SaveData& save) const {
      files.Store(save, ace::assets::SaveLayout::PROGRESS, Fail);
    }

    [[nodiscard]] int Stages() const {
      return stages;
    }

  private:
    static void Fail(const ace::assets::DataError& error) {
      FAIL(error.what());
    }

    ace::assets::SaveFiles files;
    int stages;
  };

  // A run of the game, from its start, on the real courses. It keeps the save
  // in files, as the app does.
  class Sitting {
  public:
    Sitting(const std::vector<Course>& courses, Saves saves)
        : courses(&courses),
          saves(std::move(saves)),
          game(1, {}, this->saves.Load(), {}, this->saves.Stages()) {}

    // Through the opening and the menu into Racing. False when the menu
    // doesn't let one.
    bool Race(int stage, int machine) {
      constexpr int LONGEST = 2000;
      for (int i = 0; !IsOn<ace::game::MenuScreen>(); ++i) {
        REQUIRE(i < LONGEST);
        Tick();
      }
      const ace::tests::Script script = ace::tests::ThroughMenu(
          {
              .mode = Choice::RACING,
              .machine = machine,
              .course = {.stage = stage},
          },
          {}, {}, saves.Stages());
      for (const ControlSet& held : script.Ticks()) {
        Tick(held);
      }
      constexpr int DOORS = 70;
      for (int i = 0; i < DOORS && !IsOn<RaceScreen>(); ++i) {
        Tick();
      }
      return IsOn<RaceScreen>();
    }

    // Drives until Racing is over, one way or the other.
    void Drive() {
      // Every course in its whole time, over and over.
      constexpr int LONGEST = 100'000;
      Scout scout(game.CurrentCourse());
      for (int i = 0; IsOn<RaceScreen>(); ++i) {
        REQUIRE(i < LONGEST);
        const auto& race = std::get<RaceScreen>(game.CurrentScreen());
        if (race.CurrentPhase() == RaceScreen::Phase::RACE) {
          if (race.RaceTicks() == 0) {
            // After a failure, another line than the one that led to it.
            constexpr int EVERY = 4;
            scout =
                Scout(game.CurrentCourse(),
                      EVERY + ace::game::FULL_RETRIES - game.Setup().retries);
          }
          Tick(scout(race, race.RaceTicks()));
        } else {
          // Moves the results on, and a failure.
          Tick(i % 2 == 0 ? ControlSet{Control::BUTTON} : ControlSet{});
        }
      }
    }

    template <typename Screen>
    [[nodiscard]] bool IsOn() const {
      return std::holds_alternative<Screen>(game.CurrentScreen());
    }

    [[nodiscard]] const Game& Played() const {
      return game;
    }

  private:
    void Tick(const ControlSet& held = {}) {
      game.Advance(held);
      if (const auto number = game.NeededCourse()) {
        game.GiveCourse(courses->at(static_cast<std::size_t>(number->Index())));
      }
      if (game.SaveCount() != savedCount) {
        savedCount = game.SaveCount();
        saves.Store(game.Saved());
      }
    }

    const std::vector<Course>* courses;
    Saves saves;
    Game game;
    int savedCount = 0;
  };

}  // namespace

// Each starts from a save in which the stages before have a rank, and leaves
// one with which the next stage can be begun: together they are the whole
// game. The remix's come after the original's.
TEMPLATE_TEST_CASE_SIG("a stage can be finished, and opens what it should", "",
                       ((int STAGE), STAGE), 0, 1, 2, 3, 4, 5, 6, 7, 8) {
  const bool isRemix = ace::game::IsRemix(STAGE);
  const std::vector<Course> courses =
      isRemix ? ace::tests::AllCourses() : ace::tests::PlayerCourses();
  const ace::tests::TemporaryFolder folder("stage");
  Saves saves(folder.Path(),
              isRemix ? ace::game::ALL_STAGES : ace::game::STAGES);
  if (STAGE > 0) {
    SaveData before;
    for (int stage = 0; stage < STAGE; ++stage) {
      before.Keep(stage, Rank::F);
    }
    saves.Store(before);
  }
  if (STAGE + 1 < saves.Stages()) {
    Sitting early(courses, saves);
    CHECK(!early.Race(STAGE + 1, STAGE % ace::game::MACHINES));
  }
  // The machine it opens, if any.
  const int opened = STAGE < 4 ? 4 + STAGE : 0;
  if (opened > 0) {
    Sitting early(courses, saves);
    CHECK(!early.Race(STAGE, opened));
  }
  Sitting sitting(courses, saves);
  REQUIRE(sitting.Race(STAGE, STAGE % ace::game::MACHINES));
  sitting.Drive();
  REQUIRE(sitting.IsOn<ClosingScreen>());

  // All that the next start knows.
  const SaveData kept = saves.Load();
  const auto& closing =
      std::get<ClosingScreen>(sitting.Played().CurrentScreen());
  const Rank rank = closing.StageRank();
  CHECK(rank != Rank::NONE);
  // The original's last stage was the last one left.
  CHECK(closing.ShowsCredits() == (STAGE == ace::game::STAGES - 1));
  CHECK(kept.bestRanks.at(static_cast<std::size_t>(STAGE)) == rank);
  for (int number = 0; number < ace::game::CoursesIn(STAGE); ++number) {
    const CourseNumber course{.stage = STAGE, .course = number};
    CHECK(kept.RecordOf(course).raceTime <
          courses.at(static_cast<std::size_t>(course.Index())).baseTime * 1.5);
  }
  if (STAGE + 1 < saves.Stages()) {
    Sitting next(courses, saves);
    REQUIRE(next.Race(STAGE + 1, opened));
    CHECK(next.Played().Setup().course == CourseNumber{.stage = STAGE + 1});
    CHECK(next.Played().Setup().machine == opened);
  }
}

TEST_CASE("the original's last stage opens the remix's first") {
  const std::vector<Course> courses = ace::tests::AllCourses();
  const ace::tests::TemporaryFolder folder("remix opens");
  const Saves saves(folder.Path(), ace::game::ALL_STAGES);
  SaveData before;
  for (int stage = 0; stage < ace::game::STAGES - 1; ++stage) {
    before.Keep(stage, Rank::F);
  }
  saves.Store(before);
  CHECK(!Sitting(courses, saves).Race(ace::game::STAGES, 0));
  // As a game without the remix leaves it, with the original's file alone.
  before.Keep(ace::game::STAGES - 1, Rank::F);
  std::filesystem::remove(folder.Path() / "savedata_remix.dat");
  Saves(folder.Path(), ace::game::STAGES).Store(before);
  Sitting sitting(courses, saves);
  REQUIRE(sitting.Race(ace::game::STAGES, 0));
  CHECK(sitting.Played().Setup().course ==
        CourseNumber{.stage = ace::game::STAGES});
}
