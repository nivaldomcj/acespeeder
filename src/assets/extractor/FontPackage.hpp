#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ace::assets::extractor {

  // Microsoft's free core-fonts package with Arial Black, arialb32.exe: the
  // font the original draws its text with. The player gets it from its
  // public mirror and accepts its license (docs/decisions.md).
  class FontPackage {
  public:
    static constexpr std::string_view SHA256 =
        "a425f0ffb6a1a5ede5b979ed6177f4f4f4fdef6ae7c302a7b7720ef332fec0a8";

    // Throws DataError unless it is exactly the package we know.
    explicit FontPackage(std::vector<std::uint8_t> content);

    // The license Microsoft put in the package, as UTF-8 text.
    [[nodiscard]] std::string License() const;

    // The font file itself, untouched.
    [[nodiscard]] std::vector<std::uint8_t> ReadFont() const;

    // Adds the font to a finished data folder.
    void WriteFont(const std::filesystem::path& folder) const;

  private:
    std::vector<std::uint8_t> content;
  };

}  // namespace ace::assets::extractor
