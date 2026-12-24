#include "render/text/Font.hpp"

#include "assets/files/DataError.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <string>
#include <utility>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include <stb_truetype.h>

namespace ace::render {

  namespace {

    // The original asks Windows for slanted letters of a font that has none,
    // so Windows makes them up. Measured on a picture of the original on
    // Windows XP: so far to the side for each pixel up.
    constexpr double SLANT = 0.34;

    // The smallest curve that is worth a corner, in pixels.
    constexpr float FLATNESS = 0.1f;

    void Slant(std::span<stbtt_vertex> corners) {
      const auto moved = [](auto x, auto y) {
        return static_cast<stbtt_vertex_type>(std::lround(x + SLANT * y));
      };
      for (stbtt_vertex& corner : corners) {
        corner.x = moved(corner.x, corner.y);
        corner.cx = moved(corner.cx, corner.cy);
        corner.cx1 = moved(corner.cx1, corner.cy1);
      }
    }

    struct Free {
      const stbtt_fontinfo* font = nullptr;
      void operator()(stbtt_vertex* corners) const {
        stbtt_FreeShape(font, corners);
      }
    };

  }  // namespace

  struct Font::Reader {
    stbtt_fontinfo font{};
    int ascent = 0;
    int descent = 0;

    [[nodiscard]] float ScaleFor(float cell) const {
      return cell / static_cast<float>(ascent - descent);
    }

    [[nodiscard]] int Find(char letter) const {
      return stbtt_FindGlyphIndex(&font, static_cast<unsigned char>(letter));
    }
  };

  Font::Font(std::vector<std::uint8_t> file, std::string_view name)
      : file(std::move(file)), reader(std::make_unique<Reader>()) {
    // Shorter than the list of a font's parts.
    constexpr std::size_t SHORTEST = 12;
    const auto isFont = [this] {
      if (this->file.size() < SHORTEST) {
        return false;
      }
      const int start = stbtt_GetFontOffsetForIndex(this->file.data(), 0);
      return start >= 0 &&
             stbtt_InitFont(&reader->font, this->file.data(), start) != 0;
    };
    if (!isFont()) {
      throw assets::DataError(std::string(name) + ": not a font we can read");
    }
    int gap = 0;
    stbtt_GetFontVMetrics(&reader->font, &reader->ascent, &reader->descent,
                          &gap);
  }

  Font::Font(Font&& other) noexcept = default;
  Font& Font::operator=(Font&& other) noexcept = default;
  Font::~Font() = default;

  float Font::Advance(char letter, float cell) const {
    int advance = 0;
    int bearing = 0;
    stbtt_GetGlyphHMetrics(&reader->font, reader->Find(letter), &advance,
                           &bearing);
    return static_cast<float>(advance) * reader->ScaleFor(cell);
  }

  Letter Font::Draw(char letter, const LetterShape& shape) const {
    const float scale = reader->ScaleFor(shape.cell);
    const float across = scale * shape.stretch;
    stbtt_vertex* found = nullptr;
    const int count =
        stbtt_GetGlyphShape(&reader->font, reader->Find(letter), &found);
    const std::unique_ptr<stbtt_vertex, Free> owner(found, {&reader->font});
    const std::span corners(found, static_cast<std::size_t>(count));
    if (corners.empty()) {
      return {};
    }
    if (shape.isSlanted) {
      Slant(corners);
    }
    // The outline stays within its corners, curves included.
    auto left = static_cast<float>(corners.front().x);
    float right = left;
    auto low = static_cast<float>(corners.front().y);
    float high = low;
    const auto reach = [&](auto x, auto y) {
      left = std::min(left, static_cast<float>(x));
      right = std::max(right, static_cast<float>(x));
      low = std::min(low, static_cast<float>(y));
      high = std::max(high, static_cast<float>(y));
    };
    for (const stbtt_vertex& corner : corners) {
      reach(corner.x, corner.y);
      if (corner.type == STBTT_vcurve || corner.type == STBTT_vcubic) {
        reach(corner.cx, corner.cy);
      }
      if (corner.type == STBTT_vcubic) {
        reach(corner.cx1, corner.cy1);
      }
    }
    // A free pixel all around, so that smoothing finds nothing else there.
    const int fromX = static_cast<int>(std::floor(left * across)) - 1;
    const int fromY = static_cast<int>(std::floor(-high * scale)) - 1;
    const int width = static_cast<int>(std::ceil(right * across)) + 1 - fromX;
    const int height = static_cast<int>(std::ceil(-low * scale)) + 1 - fromY;
    std::vector<std::uint8_t> covered(static_cast<std::size_t>(width) *
                                      static_cast<std::size_t>(height));
    stbtt__bitmap bitmap{
        .w = width,
        .h = height,
        .stride = width,
        .pixels = covered.data(),
    };
    stbtt_Rasterize(&bitmap, FLATNESS, corners.data(), count, across, scale,
                    0.0f, 0.0f, fromX, fromY, 1, nullptr);

    Letter drawn{
        .picture =
            {
                .width = static_cast<std::size_t>(width),
                .height = static_cast<std::size_t>(height),
            },
        .left = static_cast<float>(fromX),
        // The line the letters stand on is this far under the cell's top.
        .top = std::round(static_cast<float>(reader->ascent) * scale) +
               static_cast<float>(fromY),
    };
    drawn.picture.pixels.reserve(covered.size() *
                                 assets::Picture::BYTES_PER_PIXEL);
    for (const std::uint8_t much : covered) {
      drawn.picture.pixels.insert(drawn.picture.pixels.end(),
                                  assets::Picture::BYTES_PER_PIXEL, much);
    }
    return drawn;
  }

}  // namespace ace::render
