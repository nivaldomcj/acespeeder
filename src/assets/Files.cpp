#include "assets/Files.hpp"

#include "assets/DataError.hpp"

#include <cstddef>
#include <fstream>
#include <ios>
#include <system_error>

namespace ace::assets {

  std::string ReadTextFile(const std::filesystem::path& path) {
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    std::ifstream file(path, std::ios::binary);
    if (error || !file.is_open()) {
      throw DataError("cannot read " + path.string());
    }
    std::string text(static_cast<std::size_t>(size), '\0');
    file.read(text.data(), static_cast<std::streamsize>(size));
    // Fails when fewer bytes came than the file holds.
    if (!file) {
      throw DataError("cannot read " + path.string());
    }
    return text;
  }

  std::vector<std::uint8_t> ReadFile(const std::filesystem::path& path) {
    const std::string text = ReadTextFile(path);
    return {text.begin(), text.end()};
  }

  void WriteFile(const std::filesystem::path& path, std::string_view text) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(text.data(), static_cast<std::streamsize>(text.size()));
    file.close();
    if (!file) {
      throw DataError("cannot write " + path.string());
    }
  }

  void WriteFile(const std::filesystem::path& path, Bytes content) {
    // Plain bytes seen as characters, as streams want them.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const auto* const text = reinterpret_cast<const char*>(content.data());
    WriteFile(path, std::string_view(text, content.size()));
  }

  void ReplaceFile(const std::filesystem::path& path, std::string_view text) {
    std::filesystem::path next = path;
    next += ".new";
    WriteFile(next, text);
    std::error_code error;
    std::filesystem::rename(next, path, error);
    if (error) {
      throw DataError("cannot write " + path.string() + ": " + error.message());
    }
  }

}  // namespace ace::assets
