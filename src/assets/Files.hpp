#pragma once

#include "assets/ByteReader.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ace::assets {

  // Whole files in one go. All throw DataError with the file's path.
  std::vector<std::uint8_t> ReadFile(const std::filesystem::path& path);
  std::string ReadTextFile(const std::filesystem::path& path);
  void WriteFile(const std::filesystem::path& path, Bytes content);
  void WriteFile(const std::filesystem::path& path, std::string_view text);

  // Writes a new file beside this one, which then takes its place, so that a
  // write cut short never leaves half a file.
  void ReplaceFile(const std::filesystem::path& path, std::string_view text);

}  // namespace ace::assets
