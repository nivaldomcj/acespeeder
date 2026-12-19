// Whole stages of the real game, from the menu to the closing, as the app
// plays them: with its courses, the time limits and a save in a file. Only
// the player is made up.
#include "GamePlayer.hpp"
#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "Scout.hpp"
#include "assets/SaveFile.hpp"
#include "game/Game.hpp"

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

  // A run of the game, from its start, on the real courses. It keeps the save
  // in a file, as the app does.
  class Sitting {
  public:
    Sitting(const std::vector<Course>& courses, std::filesystem::path file)
        : courses(&courses),
          file(std::move(file)),
          game(1, {}, ace::assets::LoadSave(this->file)) {}

    // Through the opening and the menu into Racing. False when the menu
    // doesn't let one.
    bool Race(int stage, int machine) {
      constexpr int LONGEST = 2000;
      for (int i = 0; !IsOn<ace::game::MenuScreen>(); ++i) {
        REQUIRE(i < LONGEST);
        Tick();
      }
      const ace::tests::Script script = ace::tests::ThroughMenu({
          .mode = Choice::RACING,
          .machine = machine,
          .course = {.stage = stage},
      });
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
        ace::assets::StoreSave(file, game.Saved());
      }
    }

    const std::vector<Course>* courses;
    std::filesystem::path file;
    Game game;
    int savedCount = 0;
  };

}  // namespace

// Each starts from a save in which the stages before have a rank, and leaves
// one with which the next stage can be begun: together they are the whole
// game.
TEMPLATE_TEST_CASE_SIG("a stage can be finished, and opens the next", "",
                       ((int STAGE), STAGE), 0, 1, 2, 3, 4, 5) {
  const std::vector<Course> courses = ace::tests::PlayerCourses();
  const ace::tests::TemporaryFolder folder("stage");
  const std::filesystem::path file = folder.Path() / "savedata.dat";
  if (STAGE > 0) {
    SaveData before;
    for (int stage = 0; stage < STAGE; ++stage) {
      before.Keep(stage, Rank::F);
    }
    ace::assets::StoreSave(file, before);
  }
  if (STAGE + 1 < ace::game::STAGES) {
    Sitting early(courses, file);
    CHECK(!early.Race(STAGE + 1, STAGE));
  }
  Sitting sitting(courses, file);
  REQUIRE(sitting.Race(STAGE, STAGE));
  sitting.Drive();
  REQUIRE(sitting.IsOn<ClosingScreen>());

  // All that the next start knows.
  const SaveData kept = ace::assets::LoadSave(file);
  const Rank rank =
      std::get<ClosingScreen>(sitting.Played().CurrentScreen()).StageRank();
  CHECK(rank != Rank::NONE);
  CHECK(kept.bestRanks.at(static_cast<std::size_t>(STAGE)) == rank);
  for (int number = 0; number < ace::game::COURSES_PER_STAGE; ++number) {
    const CourseNumber course{.stage = STAGE, .course = number};
    CHECK(kept.RecordOf(course).raceTime <
          courses.at(static_cast<std::size_t>(course.Index())).baseTime * 1.5);
  }
  if (STAGE + 1 < ace::game::STAGES) {
    Sitting next(courses, file);
    REQUIRE(next.Race(STAGE + 1, 0));
    CHECK(next.Played().Setup().course == CourseNumber{.stage = STAGE + 1});
  }
}
