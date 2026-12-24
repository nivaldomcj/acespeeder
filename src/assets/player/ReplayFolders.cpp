#include "assets/player/ReplayFolders.hpp"

#include "assets/files/Files.hpp"
#include "assets/player/ReplayFile.hpp"

#include <cstddef>
#include <format>
#include <utility>

namespace ace::assets {

  ReplayFolders::ReplayFolders(std::filesystem::path shipped,
                               std::optional<std::filesystem::path> players)
      : shipped(std::move(shipped)), players(std::move(players)) {}

  std::string ReplayFolders::NameOf(const game::CourseNumber& number) {
    return std::format(
        "replay_{}{}_{}.dat", game::IsRemix(number.stage) ? "remix_" : "",
        game::StageInItsGame(number.stage) + 1, number.course + 1);
  }

  game::CourseSet ReplayFolders::Find() const {
    game::CourseSet found;
    for (int i = 0; i < game::COURSE_PLACES; ++i) {
      const game::CourseNumber number = game::CourseNumber::At(i);
      if (number.course >= game::CoursesIn(number.stage)) {
        continue;
      }
      const std::string name = NameOf(number);
      found.set(static_cast<std::size_t>(i),
                Exists(shipped / name) || (players && Exists(*players / name)));
    }
    return found;
  }

  std::optional<game::Replay> ReplayFolders::Load(
      const game::CourseNumber& number, const Report& report) const {
    const std::string name = NameOf(number);
    const auto read = [&](const std::filesystem::path& folder)
        -> std::optional<game::Replay> {
      const std::filesystem::path file = folder / name;
      if (!Exists(file)) {
        return std::nullopt;
      }
      try {
        return ReadReplay(ReadTextFile(file), name);
      } catch (const DataError& error) {
        report(error);
        return std::nullopt;
      }
    };
    if (players) {
      if (std::optional<game::Replay> replay = read(*players)) {
        return replay;
      }
    }
    return read(shipped);
  }

  void ReplayFolders::Store(const game::CourseNumber& number,
                            const game::Replay& replay) const {
    if (!players) {
      throw DataError("there is no folder for the player's replays");
    }
    ReplaceFile(*players / NameOf(number), WriteReplay(replay));
  }

  void ReplayFolders::DeletePlayers(const Report& report) const {
    if (!players) {
      return;
    }
    for (int i = 0; i < game::COURSE_PLACES; ++i) {
      const game::CourseNumber number = game::CourseNumber::At(i);
      if (number.course >= game::CoursesIn(number.stage)) {
        continue;
      }
      try {
        Remove(*players / NameOf(number));
      } catch (const DataError& error) {
        report(error);
      }
    }
  }

}  // namespace ace::assets
