#pragma once

#include "assets/extractor/archive/Cabinet.hpp"
#include "assets/files/Files.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <map>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace ace::tests {

  // A file outside the repository: the player's copy or our local notes
  // from it. path is relative to the repository. The test is skipped when
  // the file is not there, so call this outside of a CHECK, which would count
  // the skip as a failure.
  inline std::filesystem::path LocalPath(std::string_view path) {
    // An app on Android can't read where programs do.
    const char* const inApp = std::getenv("ACE_TEST_FILES");
    const std::filesystem::path full =
        std::filesystem::path(inApp != nullptr ? inApp : ACE_SOURCE_DIR) / path;
    if (!std::filesystem::exists(full)) {
      SKIP("needs " << path);
    }
    return full;
  }

  inline std::vector<std::uint8_t> LocalFile(std::string_view path) {
    return assets::ReadFile(LocalPath(path));
  }

  constexpr std::string_view INSTALLER = "originals/acespeeder.exe";
  // Of the remix, which not every player has.
  constexpr std::string_view REMIX_INSTALLER = "originals/acespeederremix.exe";

  // The game's files with this ending, by name. The test is skipped without
  // the player's copy.
  inline std::map<std::string, std::vector<std::uint8_t>> GameFiles(
      std::string_view ending, std::string_view installerFile = INSTALLER) {
    using assets::extractor::Cabinet;
    const std::vector<std::uint8_t> installer = LocalFile(installerFile);
    const Cabinet cabinet = Cabinet::FindIn(installer);
    const std::vector<std::uint8_t> unpacked = cabinet.Unpack();
    std::map<std::string, std::vector<std::uint8_t>> files;
    for (const Cabinet::File& file : cabinet.Files()) {
      if (file.name.ends_with(ending)) {
        const auto content = file.In(unpacked);
        files.emplace(file.name, std::vector(content.begin(), content.end()));
      }
    }
    return files;
  }

  // A new folder for one test, removed with everything in it at the end.
  // Its name is unique: two runs of the tests can overlap.
  class TemporaryFolder {
  public:
    explicit TemporaryFolder(std::string_view name)
        : path(std::filesystem::temp_directory_path() /
               std::format("ace_tests_{}_{}", name, std::random_device{}())) {
      std::filesystem::create_directories(path);
    }
    ~TemporaryFolder() {
      std::error_code ignored;
      std::filesystem::remove_all(path, ignored);
    }
    TemporaryFolder(const TemporaryFolder&) = delete;
    TemporaryFolder& operator=(const TemporaryFolder&) = delete;
    TemporaryFolder(TemporaryFolder&&) = delete;
    TemporaryFolder& operator=(TemporaryFolder&&) = delete;

    [[nodiscard]] const std::filesystem::path& Path() const {
      return path;
    }

  private:
    std::filesystem::path path;
  };

}  // namespace ace::tests
