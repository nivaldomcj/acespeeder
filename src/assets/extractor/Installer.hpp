#pragma once

#include "assets/ByteReader.hpp"
#include "assets/extractor/Cabinet.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ace::assets::extractor {

  // The player's copy of the game's installer, acespeeder.exe.
  class Installer {
  public:
    // Throws DataError unless it is exactly the one we support.
    explicit Installer(std::vector<std::uint8_t> content);
    ~Installer() = default;

    // The cabinet points into content: a move keeps those bytes in place, a
    // copy would not.
    Installer(const Installer&) = delete;
    Installer& operator=(const Installer&) = delete;
    Installer(Installer&&) = default;
    Installer& operator=(Installer&&) = default;

    [[nodiscard]] const std::vector<Cabinet::File>& Files() const;

    // Writes the data folder the game reads: the files it uses, sorted
    // into folders, the courses and the texts.
    void WriteData(const std::filesystem::path& folder) const;

    // Writes the app's icon: for Windows to a file named .ico, for Linux to
    // one named .png, for Android into a folder named res, or else as
    // AppIcon::WriteTo does.
    void WriteIcon(const std::filesystem::path& path) const;

    // One file's bytes. It unpacks the whole cabinet each time.
    [[nodiscard]] std::vector<std::uint8_t> ReadFile(
        std::string_view name) const;

  private:
    std::vector<std::uint8_t> content;
    Cabinet cabinet;
  };

}  // namespace ace::assets::extractor
