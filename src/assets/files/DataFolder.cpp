#include "assets/files/DataFolder.hpp"

#include "assets/files/DataError.hpp"
#include "assets/files/Files.hpp"
#include "assets/files/TextLines.hpp"

#include <format>
#include <string>
#include <system_error>
#include <utility>

namespace ace::assets {

  namespace {

    constexpr std::string_view MANIFEST = "manifest.txt";
    constexpr std::string_view NO_REMIX = "none";
    constexpr std::string_view HEADER =
        "# The files of AceSpeeder!, made from the player's copy of the game\n"
        "# by ace_extract.\n";

  }  // namespace

  DataFolder::DataFolder(std::filesystem::path path) : path(std::move(path)) {
    const std::filesystem::path manifest = this->path / MANIFEST;
    if (!Exists(manifest)) {
      throw DataError("the game's data is not in " + this->path.string());
    }
    const std::string text = ReadTextFile(manifest);
    TextLines lines(text, MANIFEST);
    const auto state = lines.Expect("state", 1);
    if (state.front() != "finished") {
      throw DataError("making the game's data was interrupted; make it again");
    }
    const auto version = lines.Expect("version", 1);
    if (lines.ToInt(version.front()) != VERSION) {
      throw DataError(
          "the game's data was made by another version; make it again");
    }
    const auto installer = lines.Expect("installer", 1);
    if (installer.front() != INSTALLER_SHA256) {
      throw DataError("the game's data comes from another installer");
    }
    const auto remix = lines.Expect("remix", 1);
    hasRemix = remix.front() == REMIX_SHA256;
    if (!hasRemix && remix.front() != NO_REMIX) {
      throw DataError("the game's data comes from another remix");
    }
  }

  void DataFolder::Begin(const std::filesystem::path& path) {
    std::error_code error;
    std::filesystem::create_directories(path, error);
    if (error) {
      throw DataError("cannot make the folder " + path.string());
    }
    const std::filesystem::path manifest = path / MANIFEST;
    const bool ours =
        Exists(manifest) && ReadTextFile(manifest).starts_with(HEADER);
    if (!ours && !std::filesystem::is_empty(path, error)) {
      throw DataError(path.string() +
                      " has other files in it; choose a new or empty folder");
    }
    WriteFile(manifest, std::format("{}state unfinished\n", HEADER));
    // Earlier builds put here a font of Microsoft's and the sound bank of the
    // player's own system. The game has others now, and neither may be passed
    // on, so they must not reach the apps made from this folder. The remix's
    // courses and replays must not stay when it isn't given again.
    for (const char* const old : {"fonts", "bank", "courses", "replays"}) {
      std::filesystem::remove_all(path / old, error);
      if (error) {
        throw DataError("cannot remove " + (path / old).string());
      }
    }
  }

  void DataFolder::Finish(const std::filesystem::path& path, bool hasRemix) {
    WriteFile(
        path / MANIFEST,
        std::format("{}state finished\nversion {}\ninstaller {}\nremix {}\n",
                    HEADER, VERSION, INSTALLER_SHA256,
                    hasRemix ? REMIX_SHA256 : NO_REMIX));
  }

  const std::filesystem::path& DataFolder::Path() const {
    return path;
  }

  bool DataFolder::HasRemix() const {
    return hasRemix;
  }

}  // namespace ace::assets
