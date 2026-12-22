#pragma once

#include "PlayerCourses.hpp"
#include "PlayerFiles.hpp"
#include "assets/player/ReplayFile.hpp"
#include "assets/player/ReplayFolders.hpp"
#include "game/OriginalCars.hpp"
#include "game/base/Controls.hpp"
#include "game/course/RaceSetup.hpp"
#include "game/screens/RaceScreen.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <string>
#include <vector>

namespace ace::tests {

  // Plays the shipped replays as the emulator did for a file of its
  // (analysis/phase2/tracer/sounds.py): each from the head the file gives it
  // (the course, then how many ticks of fly-by, race and results), handing
  // the race and the file to look after every tick, which reads that tick's
  // part. Returns how many races there were.
  template <typename Look>
  int PlayShippedRaces(OriginalFile& file, Look look) {
    const std::vector<game::Course> courses = PlayerCourses();
    const auto replays = GameFiles(".dat");
    int races = 0;
    for (; !file.IsAtEnd(); ++races) {
      const int index = file.Int();
      const int flyBy = file.Int();
      const int racing = file.Int();
      const int results = file.Int();
      const game::CourseNumber number = game::CourseNumber::At(index);
      const std::string name = assets::ReplayFolders::NameOf(number);
      const auto& bytes = replays.at(name);
      const game::Replay replay =
          assets::ReadReplay(std::string(bytes.begin(), bytes.end()), name);
      const game::Course& course = courses.at(static_cast<std::size_t>(index));
      game::RaceScreen race(course,
                            {
                                .mode = game::RaceMode::REPLAY,
                                .course = number,
                                .machine = replay.machine,
                            },
                            1, replay);
      const game::Controls nothing;
      for (int tick = 0; tick < flyBy + racing + results; ++tick) {
        CAPTURE(index, tick, flyBy, racing);
        static_cast<void>(race.Advance(course, nothing));
        look(race, file);
      }
      CHECK(race.CurrentPhase() == game::RaceScreen::Phase::RESULTS);
    }
    return races;
  }

}  // namespace ace::tests
