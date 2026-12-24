#pragma once

#include "assets/files/DataError.hpp"
#include "game/course/RaceSetup.hpp"
#include "game/race/Replay.hpp"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace ace::assets {

  // The replays there are to watch: the shipped ones, and those the player
  // saved in a folder of their own. Where a course has both, the player's is
  // played and the shipped one stays as it is. The original writes the
  // player's over it.
  class ReplayFolders {
  public:
    // players: none when the system has no folder for the game's own files.
    ReplayFolders(std::filesystem::path shipped,
                  std::optional<std::filesystem::path> players);

    // The name of a course's replay, the same in both folders. The remix's
    // have the names it gives its own, such as replay_remix_1_1.dat.
    static std::string NameOf(const game::CourseNumber& number);

    // The courses that have a replay.
    [[nodiscard]] game::CourseSet Find() const;

    // Told why a file that is there can't be played.
    using Report = std::function<void(const DataError&)>;

    // A course's replay, or none. When the player's is damaged, the shipped
    // one takes its place.
    [[nodiscard]] std::optional<game::Replay> Load(
        const game::CourseNumber& number, const Report& report) const;

    // Keeps a replay as the player's. Throws a DataError when it can't.
    void Store(const game::CourseNumber& number,
               const game::Replay& replay) const;

    // Takes all of the player's away; the shipped ones stay. Told why one
    // can't go, after which the others still do.
    void DeletePlayers(const Report& report) const;

  private:
    std::filesystem::path shipped;
    std::optional<std::filesystem::path> players;
  };

}  // namespace ace::assets
