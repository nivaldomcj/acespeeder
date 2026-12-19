#include "assets/extractor/IconReader.hpp"

#include "assets/DataError.hpp"
#include "assets/Files.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <string_view>
#include <system_error>

namespace ace::assets::extractor {

  namespace {

    // The bitmap of the icon: a header, 256 colors, a number of a color for
    // each pixel and a bit for each that can't be seen, both from the bottom
    // row up. Addresses are allowed in the extractor's code (AGENTS.md).
    constexpr std::uint32_t ICON = 0x4ECF48;
    constexpr std::uint32_t SIDE = 48;
    constexpr std::uint32_t COLORS = ICON + 40;
    constexpr std::uint32_t PIXELS = COLORS + 256 * 4;
    constexpr std::uint32_t HIDDEN = PIXELS + SIDE * SIDE;

    // One of the icon's colors, and what it is in both looks.
    struct Paint {
      // As in the program: 0x00RRGGBB.
      std::uint32_t color = 0;
      std::string_view light;
      std::string_view dark;
    };

    // On a dark ground black turns white, and the others get lighter.
    constexpr std::array<Paint, 3> PAINTS{
        {
            {.color = 0x040404, .light = "#040404", .dark = "#ffffff"},
            {.color = 0x808080, .light = "#808080", .dark = "#787c86"},
            {.color = 0x0000FF, .light = "#0000ff", .dark = "#466eff"},
        },
    };

    // The marks without the glass, the shadow and the shine that Icon
    // Composer gives them otherwise. Tinted, the light parts count.
    constexpr std::string_view DOCUMENT = R"({
  "fill-specializations": [
    { "value": { "solid": "srgb:0.85098,0.86275,0.89020,1.00000" } },
    {
      "appearance": "dark",
      "value": { "solid": "srgb:0.07059,0.07843,0.10588,1.00000" }
    }
  ],
  "groups": [
    {
      "layers": [
        {
          "glass": false,
          "image-name-specializations": [
            { "value": "light.svg" },
            { "appearance": "dark", "value": "dark.svg" },
            { "appearance": "tinted", "value": "dark.svg" }
          ],
          "name": "marks"
        }
      ],
      "shadow": { "kind": "none", "opacity": 0 },
      "specular": false,
      "translucency": { "enabled": false, "value": 0.5 }
    }
  ],
  "supported-platforms": { "squares": "shared" }
}
)";

    // The color at a place from the left and from the top, or none where
    // the icon lets through what is behind it.
    std::optional<std::uint32_t> ColorAt(const ProgramMemory& program,
                                         std::uint32_t x, std::uint32_t y) {
      const std::uint32_t row = SIDE - 1 - y;
      // Each row of bits fills whole groups of four bytes.
      constexpr std::uint32_t ROW_OF_BITS = (SIDE + 31) / 32 * 4;
      const std::uint32_t bits =
          program.Read<std::uint8_t>(HIDDEN + row * ROW_OF_BITS + x / 8);
      if ((bits >> (7 - x % 8) & 1U) != 0) {
        return std::nullopt;
      }
      const auto number = program.Read<std::uint8_t>(PIXELS + row * SIDE + x);
      return program.Read<std::uint32_t>(COLORS + number * 4U) & 0xFFFFFFU;
    }

    // All pixels of one color as one shape, so that no seams show between
    // them: a rectangle for each run of them in a row.
    std::string ShapeOf(const ProgramMemory& program, std::uint32_t color) {
      // The picture is 1,024 units wide, with the icon in its middle.
      constexpr std::uint32_t UNITS = 16;
      constexpr std::uint32_t EDGE = (1024 - SIDE * UNITS) / 2;
      std::string shape;
      for (std::uint32_t y = 0; y < SIDE; ++y) {
        for (std::uint32_t x = 0; x < SIDE; ++x) {
          const std::uint32_t start = x;
          while (x < SIDE && ColorAt(program, x, y) == color) {
            ++x;
          }
          if (x != start) {
            shape += std::format("M{} {}h{}v{}h-{}z", EDGE + start * UNITS,
                                 EDGE + y * UNITS, (x - start) * UNITS, UNITS,
                                 (x - start) * UNITS);
          }
        }
      }
      return shape;
    }

    void CheckIcon(const ProgramMemory& program) {
      const bool isKnown = program.Read<std::uint32_t>(ICON) == 40 &&
                           program.Read<std::uint32_t>(ICON + 4) == SIDE &&
                           // Pixels and bits are counted together.
                           program.Read<std::uint32_t>(ICON + 8) == SIDE * 2 &&
                           program.Read<std::uint16_t>(ICON + 14) == 8;
      if (!isKnown) {
        throw DataError("the program's icon is not where we know it");
      }
      for (std::uint32_t y = 0; y < SIDE; ++y) {
        for (std::uint32_t x = 0; x < SIDE; ++x) {
          const std::optional<std::uint32_t> color = ColorAt(program, x, y);
          if (color && std::ranges::find(PAINTS, *color, &Paint::color) ==
                           PAINTS.end()) {
            throw DataError("the program's icon has a color we don't know");
          }
        }
      }
    }

  }  // namespace

  AppIcon ReadIcon(const ProgramMemory& program) {
    CheckIcon(program);
    constexpr std::string_view START =
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1024\" "
        "height=\"1024\" viewBox=\"0 0 1024 1024\">\n";
    AppIcon icon{.light = std::string(START), .dark = std::string(START)};
    for (const Paint& paint : PAINTS) {
      const std::string shape = ShapeOf(program, paint.color);
      icon.light +=
          std::format("  <path fill=\"{}\" d=\"{}\"/>\n", paint.light, shape);
      icon.dark +=
          std::format("  <path fill=\"{}\" d=\"{}\"/>\n", paint.dark, shape);
    }
    icon.light += "</svg>\n";
    icon.dark += "</svg>\n";
    return icon;
  }

  void AppIcon::WriteTo(const std::filesystem::path& document) const {
    const std::filesystem::path pictures = document / "Assets";
    std::error_code error;
    std::filesystem::create_directories(pictures, error);
    if (error) {
      throw DataError(pictures.string() + ": " + error.message());
    }
    WriteFile(pictures / "light.svg", light);
    WriteFile(pictures / "dark.svg", dark);
    WriteFile(document / "icon.json", DOCUMENT);
  }

}  // namespace ace::assets::extractor
