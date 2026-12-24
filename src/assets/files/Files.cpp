#include "assets/files/Files.hpp"

#include "assets/files/DataError.hpp"

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <ios>
#include <system_error>
#include <utility>

namespace ace::assets {

  namespace {

    struct Mounted {
      std::filesystem::path place;
      std::shared_ptr<const Package> package;
    };

    // One for the whole program, as the disk is.
    Mounted& TheMounted() {
      static Mounted mounted;
      return mounted;
    }

    // None for a file of the system's.
    const Package* PackageOf(const std::filesystem::path& path) {
      const Mounted& mounted = TheMounted();
      if (!mounted.package || std::ranges::mismatch(mounted.place, path).in1 !=
                                  mounted.place.end()) {
        return nullptr;
      }
      return mounted.package.get();
    }

  }  // namespace

  void Mount(std::filesystem::path place,
             std::shared_ptr<const Package> package) {
    TheMounted() = {
        .place = std::move(place),
        .package = std::move(package),
    };
  }

  bool Exists(const std::filesystem::path& path) {
    if (const Package* const package = PackageOf(path)) {
      return package->Has(path.generic_string());
    }
    std::error_code ignored;
    return std::filesystem::exists(path, ignored);
  }

  std::vector<std::filesystem::path> FilesIn(
      const std::filesystem::path& folder) {
    std::vector<std::filesystem::path> files;
    if (const Package* const package = PackageOf(folder)) {
      const auto names = package->NamesIn(folder.generic_string());
      if (!names) {
        throw DataError("cannot read " + folder.string());
      }
      for (const std::string& name : *names) {
        files.push_back(folder / name);
      }
      return files;
    }
    try {
      for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        files.push_back(entry.path());
      }
    } catch (const std::filesystem::filesystem_error&) {
      throw DataError("cannot read " + folder.string());
    }
    return files;
  }

  std::string ReadTextFile(const std::filesystem::path& path) {
    if (const Package* const package = PackageOf(path)) {
      std::optional<std::string> text = package->Read(path.generic_string());
      if (!text) {
        throw DataError("cannot read " + path.string());
      }
      return *std::move(text);
    }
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

  void Remove(const std::filesystem::path& path) {
    std::error_code error;
    std::filesystem::remove(path, error);
    if (error) {
      throw DataError("cannot delete " + path.string() + ": " +
                      error.message());
    }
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
