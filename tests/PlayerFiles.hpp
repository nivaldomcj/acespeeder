#pragma once

#include "assets/Files.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <filesystem>
#include <format>
#include <random>
#include <string_view>
#include <vector>

namespace ace::tests {

  // A file outside the repository: the player's copy or our local notes
  // from it. path is relative to the repository. The test is skipped when
  // the file is not there.
  inline std::filesystem::path LocalPath(std::string_view path) {
    const std::filesystem::path full =
        std::filesystem::path(ACE_SOURCE_DIR) / path;
    if (!std::filesystem::exists(full)) {
      SKIP("needs " << path);
    }
    return full;
  }

  inline std::vector<std::uint8_t> LocalFile(std::string_view path) {
    return assets::ReadFile(LocalPath(path));
  }

  constexpr std::string_view INSTALLER = "originals/acespeeder.exe";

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
