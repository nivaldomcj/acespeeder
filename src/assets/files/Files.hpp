#pragma once

#include "assets/files/ByteReader.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ace::assets {

  // Files that no path of the system leads to: on Android the game's data is
  // inside the app. Names have a / between their parts.
  class Package {
  public:
    Package() = default;
    virtual ~Package() = default;
    Package(const Package&) = delete;
    Package& operator=(const Package&) = delete;
    Package(Package&&) = delete;
    Package& operator=(Package&&) = delete;

    [[nodiscard]] virtual bool Has(const std::string& name) const = 0;
    // None if there is no such file.
    [[nodiscard]] virtual std::optional<std::string> Read(
        const std::string& name) const = 0;
    // The names alone, without the folder's. None if there is no such folder.
    [[nodiscard]] virtual std::optional<std::vector<std::string>> NamesIn(
        const std::string& folder) const = 0;
  };

  // From now on this path and all below it are the package's, for everybody
  // who reads here. There is one at most; nullptr takes it away.
  void Mount(std::filesystem::path place,
             std::shared_ptr<const Package> package);

  bool Exists(const std::filesystem::path& path);

  // The paths of all that is in a folder. Throws DataError.
  std::vector<std::filesystem::path> FilesIn(
      const std::filesystem::path& folder);

  // Whole files in one go. All throw DataError with the file's path.
  std::vector<std::uint8_t> ReadFile(const std::filesystem::path& path);
  std::string ReadTextFile(const std::filesystem::path& path);
  void WriteFile(const std::filesystem::path& path, Bytes content);
  void WriteFile(const std::filesystem::path& path, std::string_view text);

  // Takes a file away, if there is one. Throws DataError when it can't.
  void Remove(const std::filesystem::path& path);

  // Writes a new file beside this one, which then takes its place, so that a
  // write cut short never leaves half a file.
  void ReplaceFile(const std::filesystem::path& path, std::string_view text);

}  // namespace ace::assets
