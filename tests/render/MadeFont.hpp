#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

namespace ace::tests {

  // A TrueType font made up in code. Its cell is 1,000 units high, 800 of
  // them above the line. The drawn letter is a bar from (100, 0) to (300, 800)
  // and 400 wide; every other letter is empty and 500 wide.
  inline std::vector<std::uint8_t> MadeFont(char drawn = 'I') {
    using Bytes = std::vector<std::uint8_t>;
    // Highest byte first, as in every TrueType file.
    const auto add16 = [](Bytes& bytes, int value) {
      const auto bits = static_cast<std::uint32_t>(value);
      bytes.push_back(static_cast<std::uint8_t>(bits >> 8U));
      bytes.push_back(static_cast<std::uint8_t>(bits));
    };
    const auto add32 = [&](Bytes& bytes, std::size_t value) {
      add16(bytes, static_cast<int>(value >> 16U));
      add16(bytes, static_cast<int>(value & 0xFFFFU));
    };
    const auto of16 = [&](const std::vector<int>& values) {
      Bytes bytes;
      for (const int value : values) {
        add16(bytes, value);
      }
      return bytes;
    };

    // One list of 256 letters, for Unicode.
    Bytes cmap = of16({0, 1, 0, 3, 0, 12, 0, 262, 0});
    for (int letter = 0; letter < 256; ++letter) {
      cmap.push_back(letter == drawn ? 1 : 0);
    }
    // One outline of four corners, each with its way from the last one.
    Bytes glyf = of16({1, 100, 0, 300, 800, 3, 0});
    glyf.insert(glyf.end(), 4, 1);
    for (const int step : {100, 0, 200, 0, 0, 800, 0, -800}) {
      add16(glyf, step);
    }
    const std::vector<std::pair<std::string_view, Bytes>> tables{
        {"cmap", cmap},
        {"glyf", glyf},
        // 1,000 units to the em; the last but one: short places in loca.
        {
            "head",
            of16({
                1, 0, 0, 0, 0, 0, 0, 0, 0, 1000, 0, 0, 0, 0,
                0, 0, 0, 0, 0, 0, 0, 0, 0, 0,    0, 0, 0,
            }),
        },
        {
            "hhea",
            of16({1, 0, 800, -200, 0, 500, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2}),
        },
        {"hmtx", of16({500, 0, 400, 100})},
        {"loca", of16({0, 0, static_cast<int>(glyf.size() / 2)})},
        {"maxp", of16({1, 0, 2})},
    };
    Bytes file = of16({1, 0, static_cast<int>(tables.size()), 0, 0, 0});
    std::size_t place = 12 + tables.size() * 16;
    for (const auto& [name, content] : tables) {
      file.insert(file.end(), name.begin(), name.end());
      add32(file, 0);
      add32(file, place);
      add32(file, content.size());
      place += content.size();
    }
    for (const auto& [name, content] : tables) {
      file.insert(file.end(), content.begin(), content.end());
    }
    return file;
  }

}  // namespace ace::tests
