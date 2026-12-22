#include "assets/extractor/program/IconReader.hpp"

#include "assets/files/DataError.hpp"
#include "assets/files/Files.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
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

    // One of the icon's colors, and what it is in both looks, all as
    // 0x00RRGGBB.
    struct Paint {
      std::uint32_t color = 0;
      std::uint32_t light = 0;
      std::uint32_t dark = 0;
      // How much of it is left where all marks have the same color.
      float strength = 1.0f;
    };

    // On a dark ground black turns white, and the others get lighter.
    constexpr std::array<Paint, 3> PAINTS{
        {
            {.color = 0x040404, .light = 0x040404, .dark = 0xFFFFFF},
            {
                .color = 0x808080,
                .light = 0x808080,
                .dark = 0x787C86,
                .strength = 0.5f,
            },
            {.color = 0x0000FF, .light = 0x0000FF, .dark = 0x466EFF},
        },
    };

    // What is behind the light marks, as in DOCUMENT below.
    constexpr std::uint32_t LIGHT_GROUND = 0xD9DCE3;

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

    // Which of Android's layers is what: its ground, the marks and the marks
    // in one color. Older phones don't look at the last.
    constexpr std::string_view ANDROID_ICON =
        R"(<?xml version="1.0" encoding="utf-8"?>
<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
  <background android:drawable="@color/icon_ground" />
  <foreground android:drawable="@drawable/icon_marks" />
  <monochrome android:drawable="@drawable/icon_shape" />
</adaptive-icon>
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

    // The lowest byte first; what the value has no byte for is 0.
    void Add(std::vector<std::uint8_t>& bytes, std::uint64_t value, int count) {
      for (int i = 0; i < count; ++i) {
        bytes.push_back(static_cast<std::uint8_t>(value & 0xFFU));
        value >>= 8U;
      }
    }

    // The color of a point of the light look, whose sides go from 0 to 1, or
    // none outside its plate with round corners.
    std::optional<std::uint32_t> LightAt(const ProgramMemory& program, float x,
                                         float y) {
      constexpr float ROUND = 0.21f;
      // The marks fill three quarters, as in the pictures above.
      constexpr float MARKS = 0.75f;
      const auto past = [](float place) {
        return std::max({ROUND - place, place - (1.0f - ROUND), 0.0f});
      };
      if (past(x) * past(x) + past(y) * past(y) > ROUND * ROUND) {
        return std::nullopt;
      }
      const auto pixel = [](float place) {
        return std::floor(((place - 0.5f) / MARKS + 0.5f) *
                          static_cast<float>(SIDE));
      };
      const float column = pixel(x);
      const float row = pixel(y);
      constexpr auto END = static_cast<float>(SIDE);
      if (column < 0.0f || column >= END || row < 0.0f || row >= END) {
        return LIGHT_GROUND;
      }
      const std::optional<std::uint32_t> color =
          ColorAt(program, static_cast<std::uint32_t>(column),
                  static_cast<std::uint32_t>(row));
      return color ? std::ranges::find(PAINTS, *color, &Paint::color)->light
                   : LIGHT_GROUND;
    }

    // The light look in one size: blue, green, red and how opaque it is for
    // each pixel, row by row from the top.
    std::vector<std::uint8_t> LightPixels(const ProgramMemory& program,
                                          std::uint32_t size) {
      // So many points a pixel, each way.
      constexpr std::uint32_t POINTS = 8;
      std::vector<std::uint8_t> pixels;
      const auto place = [&](std::uint32_t pixel, std::uint32_t point) {
        return (static_cast<float>(pixel * POINTS + point) + 0.5f) /
               static_cast<float>(size * POINTS);
      };
      for (std::uint32_t y = 0; y < size; ++y) {
        for (std::uint32_t x = 0; x < size; ++x) {
          std::array<std::uint32_t, 3> sums{};
          std::uint32_t seen = 0;
          for (std::uint32_t point = 0; point < POINTS * POINTS; ++point) {
            const std::optional<std::uint32_t> color = LightAt(
                program, place(x, point % POINTS), place(y, point / POINTS));
            if (!color) {
              continue;
            }
            ++seen;
            for (std::size_t part = 0; part < sums.size(); ++part) {
              sums.at(part) += *color >> (8 * part) & 0xFFU;
            }
          }
          for (const std::uint32_t sum : sums) {
            Add(pixels, seen == 0 ? 0 : sum / seen, 1);
          }
          Add(pixels, seen * 255 / (POINTS * POINTS), 1);
        }
      }
      return pixels;
    }

    // One size of the icon: a bitmap, from the bottom row up, and then the
    // old way to say what is hidden, left empty.
    std::vector<std::uint8_t> WindowsBitmap(const ProgramMemory& program,
                                            std::uint32_t size) {
      std::vector<std::uint8_t> bitmap;
      Add(bitmap, 40, 4);
      Add(bitmap, size, 4);
      // Twice as high as it is: the colors, then a mask.
      Add(bitmap, std::uint64_t{size} * 2, 4);
      Add(bitmap, 1, 2);
      Add(bitmap, 32, 2);
      Add(bitmap, 0, 24);
      const std::vector<std::uint8_t> pixels = LightPixels(program, size);
      const std::size_t width = std::size_t{size} * 4;
      for (std::size_t y = size; y-- > 0;) {
        const auto row = std::span(pixels).subspan(y * width, width);
        bitmap.insert(bitmap.end(), row.begin(), row.end());
      }
      bitmap.resize(bitmap.size() +
                    std::size_t{size} * std::size_t{(size + 31) / 32} * 4);
      return bitmap;
    }

    std::vector<std::uint8_t> WindowsIcon(const ProgramMemory& program) {
      constexpr std::array<std::uint32_t, 9> SIZES{
          16, 20, 24, 32, 40, 48, 64, 128, 256,
      };
      constexpr std::size_t ENTRY = 16;
      std::vector<std::uint8_t> file;
      Add(file, 0, 2);
      Add(file, 1, 2);
      Add(file, SIZES.size(), 2);
      std::vector<std::uint8_t> bitmaps;
      for (const std::uint32_t size : SIZES) {
        const std::vector<std::uint8_t> bitmap = WindowsBitmap(program, size);
        // 256 is written as 0.
        Add(file, size % 256, 1);
        Add(file, size % 256, 1);
        Add(file, 0, 2);
        Add(file, 1, 2);
        Add(file, 32, 2);
        Add(file, bitmap.size(), 4);
        Add(file, 6 + SIZES.size() * ENTRY + bitmaps.size(), 4);
        bitmaps.insert(bitmaps.end(), bitmap.begin(), bitmap.end());
      }
      file.insert(file.end(), bitmaps.begin(), bitmaps.end());
      return file;
    }

    // The highest byte first, as PNG files have them.
    void AddHighFirst(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
      for (const unsigned shift : {24U, 16U, 8U, 0U}) {
        bytes.push_back(static_cast<std::uint8_t>(value >> shift & 0xFFU));
      }
    }

    // A part of a PNG file: its length, name, content and check.
    void AddPart(std::vector<std::uint8_t>& file, std::string_view name,
                 std::span<const std::uint8_t> content) {
      AddHighFirst(file, static_cast<std::uint32_t>(content.size()));
      const std::size_t start = file.size();
      file.insert(file.end(), name.begin(), name.end());
      file.insert(file.end(), content.begin(), content.end());
      std::uint32_t check = 0xFFFFFFFF;
      for (const std::uint8_t byte : std::span(file).subspan(start)) {
        check ^= byte;
        for (int bit = 0; bit < 8; ++bit) {
          check = check >> 1U ^ ((check & 1U) != 0 ? 0xEDB88320U : 0U);
        }
      }
      AddHighFirst(file, ~check);
    }

    // The bytes as a zlib stream that isn't packed any smaller.
    std::vector<std::uint8_t> Stored(std::span<const std::uint8_t> bytes) {
      constexpr std::size_t MOST = 0xFFFF;
      std::vector<std::uint8_t> stream{0x78, 0x01};
      for (std::size_t at = 0; at < bytes.size(); at += MOST) {
        const auto part = bytes.subspan(at, std::min(MOST, bytes.size() - at));
        Add(stream, at + MOST >= bytes.size() ? 1 : 0, 1);
        Add(stream, part.size(), 2);
        Add(stream, ~part.size(), 2);
        stream.insert(stream.end(), part.begin(), part.end());
      }
      std::uint32_t sum = 1;
      std::uint32_t sumOfSums = 0;
      for (const std::uint8_t byte : bytes) {
        sum = (sum + byte) % 65521;
        sumOfSums = (sumOfSums + sum) % 65521;
      }
      AddHighFirst(stream, sumOfSums << 16U | sum);
      return stream;
    }

    std::vector<std::uint8_t> PictureIcon(const ProgramMemory& program) {
      constexpr std::uint32_t SIZE = 256;
      const std::vector<std::uint8_t> pixels = LightPixels(program, SIZE);
      std::vector<std::uint8_t> rows;
      for (std::size_t i = 0; i < pixels.size(); i += 4) {
        if (i % (std::size_t{SIZE} * 4) == 0) {
          // This row is written as it is.
          rows.push_back(0);
        }
        for (const std::size_t part : {2U, 1U, 0U, 3U}) {
          rows.push_back(pixels.at(i + part));
        }
      }
      std::vector<std::uint8_t> header;
      AddHighFirst(header, SIZE);
      AddHighFirst(header, SIZE);
      // 8 bits for each of red, green, blue and how opaque it is.
      header.insert(header.end(), {8, 6, 0, 0, 0});
      std::vector<std::uint8_t> file{
          0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n',
      };
      AddPart(file, "IHDR", header);
      AddPart(file, "IDAT", Stored(rows));
      AddPart(file, "IEND", {});
      return file;
    }

    void MakeFolder(const std::filesystem::path& folder) {
      std::error_code error;
      std::filesystem::create_directories(folder, error);
      if (error) {
        throw DataError(folder.string() + ": " + error.message());
      }
    }

  }  // namespace

  AppIcon ReadIcon(const ProgramMemory& program) {
    CheckIcon(program);
    constexpr std::string_view START =
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1024\" "
        "height=\"1024\" viewBox=\"0 0 1024 1024\">\n";
    // A layer is half as wide again as what a phone shows of it. So the
    // marks are as large on the plate as in the pictures above, and lie
    // within the circle that every phone leaves whole.
    constexpr std::string_view ANDROID_START =
        "<vector xmlns:android=\"http://schemas.android.com/apk/res/android\" "
        "android:width=\"108dp\" android:height=\"108dp\" "
        "android:viewportWidth=\"1536\" android:viewportHeight=\"1536\">\n"
        "  <group android:translateX=\"256\" android:translateY=\"256\">\n";
    constexpr std::string_view ANDROID_END = "  </group>\n</vector>\n";
    AppIcon icon{
        .light = std::string(START),
        .dark = std::string(START),
        .windows = WindowsIcon(program),
        .picture = PictureIcon(program),
        .androidMarks = std::string(ANDROID_START),
        .androidShape = std::string(ANDROID_START),
    };
    for (const Paint& paint : PAINTS) {
      const std::string shape = ShapeOf(program, paint.color);
      icon.light += std::format("  <path fill=\"#{:06x}\" d=\"{}\"/>\n",
                                paint.light, shape);
      icon.dark += std::format("  <path fill=\"#{:06x}\" d=\"{}\"/>\n",
                               paint.dark, shape);
      icon.androidMarks += std::format(
          "    <path android:fillColor=\"#{:06x}\" android:pathData=\"{}\" "
          "/>\n",
          paint.light, shape);
      icon.androidShape += std::format(
          "    <path android:fillColor=\"#ffffff\" "
          "android:fillAlpha=\"{:.1f}\" android:pathData=\"{}\" />\n",
          paint.strength, shape);
    }
    icon.androidMarks += ANDROID_END;
    icon.androidShape += ANDROID_END;
    icon.light += "</svg>\n";
    icon.dark += "</svg>\n";
    return icon;
  }

  void AppIcon::WriteTo(const std::filesystem::path& document) const {
    const std::filesystem::path pictures = document / "Assets";
    MakeFolder(pictures);
    WriteFile(pictures / "light.svg", light);
    WriteFile(pictures / "dark.svg", dark);
    WriteFile(document / "icon.json", DOCUMENT);
  }

  void AppIcon::WriteToAndroid(const std::filesystem::path& resources) const {
    for (const std::string_view folder : {"drawable", "mipmap", "values"}) {
      MakeFolder(resources / folder);
    }
    WriteFile(resources / "drawable" / "icon_marks.xml", androidMarks);
    WriteFile(resources / "drawable" / "icon_shape.xml", androidShape);
    WriteFile(resources / "mipmap" / "icon.xml", ANDROID_ICON);
    WriteFile(resources / "values" / "icon.xml",
              std::format("<resources>\n  <color name=\"icon_ground\">#{:06x}"
                          "</color>\n</resources>\n",
                          LIGHT_GROUND));
  }

}  // namespace ace::assets::extractor
