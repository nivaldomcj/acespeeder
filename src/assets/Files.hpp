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

}  // namespace ace::assets
