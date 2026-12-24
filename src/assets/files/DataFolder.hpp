#pragma once

#include <filesystem>
#include <string_view>

namespace ace::assets {

  // The folder with the game's files, made from the player's installers by
  // ace_extract: AceSpeeder!'s, and the remix's for its courses when the
  // player has it. Its manifest says which installers it came from and the
  // version of the data, so the game never runs on data it was not built
  // for.
  class DataFolder {
  public:
    // Raise it whenever ace_extract writes something differently, comments
    // aside, or the build adds something else that the game needs. It does
    // without the enlarged textures.
    static constexpr int VERSION = 5;

    // The one installer we support, acespeeder.exe.
    static constexpr std::string_view INSTALLER_SHA256 =
        "691399f076f114b76185c9560719e36db3246f8f3cece33ac168e45226533f73";
    // The one of the remix, acespeederremix.exe.
    static constexpr std::string_view REMIX_SHA256 =
        "03c992c847712a63a8399ae666cfb3ef507acc4b74b469269200aa4af46f6390";

    // Opens a finished folder. Throws DataError when it is missing, not
    // finished, from another installer or of another version.
    explicit DataFolder(std::filesystem::path path);

    // For ace_extract: readies a folder for writing and marks it as not
    // finished. It must be new, empty or an earlier data folder: anything
    // else is the player's and is left alone (DataError). An earlier data
    // folder loses the font and the sound bank earlier builds put in it, and
    // its courses and replays, which may have been the remix's too.
    static void Begin(const std::filesystem::path& path);

    // For ace_extract: marks the folder as finished.
    static void Finish(const std::filesystem::path& path,
                       bool hasRemix = false);

    [[nodiscard]] const std::filesystem::path& Path() const;

    // Whether the remix's courses are in it, after the original's.
    [[nodiscard]] bool HasRemix() const;

  private:
    std::filesystem::path path;
    bool hasRemix = false;
  };

}  // namespace ace::assets
