#pragma once

#include "assets/extractor/archive/Cabinet.hpp"
#include "assets/extractor/program/Edition.hpp"
#include "assets/files/ByteReader.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ace::assets::extractor {

  // The player's copy of the game's installer, acespeeder.exe, or of the
  // remix's, acespeederremix.exe.
  class Installer {
  public:
    // Throws DataError unless it is exactly the one we support.
    explicit Installer(std::vector<std::uint8_t> content,
                       Edition edition = Edition::ORIGINAL);
    ~Installer() = default;

    // The cabinet points into content: a move keeps those bytes in place, a
    // copy would not.
    Installer(const Installer&) = delete;
    Installer& operator=(const Installer&) = delete;
    Installer(Installer&&) = default;
    Installer& operator=(Installer&&) = default;

    [[nodiscard]] const std::vector<Cabinet::File>& Files() const;

    // Writes the data folder the game reads: the files it uses, sorted
    // into folders, the courses and the texts. With the remix, which the
    // player may have too, its courses and replays as well: all else is the
    // same in both games, or only for the remix's own opening. For the
    // original's installer.
    void WriteData(const std::filesystem::path& folder,
                   const std::optional<Installer>& remix = std::nullopt) const;

    // Writes the app's icon: for Windows to a file named .ico, for Linux to
    // one named .png, for Android into a folder named res, or else as
    // AppIcon::WriteTo does.
    void WriteIcon(const std::filesystem::path& path) const;

    // One file's bytes. It unpacks the whole cabinet each time.
    [[nodiscard]] std::vector<std::uint8_t> ReadFile(
        std::string_view name) const;

  private:
    // Writes this edition's courses. Its stages follow on from firstStage.
    void WriteCourses(const std::filesystem::path& folder, Bytes unpacked,
                      int firstStage) const;
    // Writes the files with this ending.
    void WriteFiles(const std::filesystem::path& folder, Bytes unpacked,
                    std::string_view ending) const;

    Edition edition;
    std::vector<std::uint8_t> content;
    Cabinet cabinet;
  };

}  // namespace ace::assets::extractor
