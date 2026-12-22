#pragma once

#include <filesystem>
#include <string_view>

namespace ace::assets {

  // The folder with the game's files, made from the player's installer by
  // ace_extract. Its manifest says which installer it came from and the
  // version of the data, so the game never runs on data it was not built
  // for.
  class DataFolder {
  public:
    // Raise it whenever ace_extract writes something differently, or the
    // build adds something else.
    static constexpr int VERSION = 4;

    // The one installer we support, acespeeder.exe.
    static constexpr std::string_view INSTALLER_SHA256 =
        "691399f076f114b76185c9560719e36db3246f8f3cece33ac168e45226533f73";

    // Opens a finished folder. Throws DataError when it is missing, not
    // finished, from another installer or of another version.
    explicit DataFolder(std::filesystem::path path);

    // For ace_extract: readies a folder for writing and marks it as not
    // finished. It must be new, empty or an earlier data folder: anything
    // else is the player's and is left alone (DataError). An earlier data
    // folder loses the font and the sound bank earlier builds put in it.
    static void Begin(const std::filesystem::path& path);

    // For ace_extract: marks the folder as finished.
    static void Finish(const std::filesystem::path& path);

    [[nodiscard]] const std::filesystem::path& Path() const;

  private:
    std::filesystem::path path;
  };

}  // namespace ace::assets
