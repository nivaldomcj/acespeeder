#include "assets/DataFolder.hpp"

#include "assets/DataError.hpp"
#include "assets/Files.hpp"
#include "assets/TextLines.hpp"

#include <format>
#include <string>
#include <system_error>
#include <utility>

namespace ace::assets {

  namespace {

    constexpr std::string_view MANIFEST = "manifest.txt";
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
    // Earlier builds put here the font of the game's words, which the game
    // now carries itself. That font's license lets it go nowhere but in its
    // maker's package, so it must not reach the apps made from this folder.
    std::filesystem::remove_all(path / "fonts", error);
    if (error) {
      throw DataError("cannot remove " + (path / "fonts").string());
    }
  }

  void DataFolder::Finish(const std::filesystem::path& path) {
    WriteFile(path / MANIFEST,
              std::format("{}state finished\nversion {}\ninstaller {}\n",
                          HEADER, VERSION, INSTALLER_SHA256));
  }

  const std::filesystem::path& DataFolder::Path() const {
    return path;
  }

}  // namespace ace::assets
