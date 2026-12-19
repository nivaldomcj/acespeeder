#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace ace::assets::extractor {

  // The instruments that play the game's music: the DLS file that comes with
  // the player's own system, or a free SF2 file (docs/decisions.md).
  class SoundBank {
  public:
    // Throws DataError when it is neither. Apple's DLS file says how loud a
    // note stays while it is held in plain thousandths, where the format has
    // them times 65,536: they are put right, or every held note would die
    // away.
    explicit SoundBank(std::vector<std::uint8_t> content);

    // With what was put right.
    [[nodiscard]] const std::vector<std::uint8_t>& Content() const;

    // Adds it to a finished data folder, in the place of any other.
    void WriteTo(const std::filesystem::path& folder) const;

  private:
    std::vector<std::uint8_t> content;
    bool isDls = false;
  };

}  // namespace ace::assets::extractor
