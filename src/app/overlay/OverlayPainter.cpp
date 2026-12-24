#include "app/overlay/OverlayPainter.hpp"

#include "assets/files/Files.hpp"
#include "assets/formats/Picture.hpp"
#include "render/text/Rim.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ace::app {

  namespace {

    // By Sheet. Original: 0x419d70 for most of them.
    constexpr std::array<std::string_view, SHEETS> FILES{
        "power.bmp",
        "ace.bmp",
        "info.bmp",
        "remix.bmp",
    };

    bool Shines(Sheet sheet) {
      return sheet == Sheet::NAME || sheet == Sheet::WORDS ||
             sheet == Sheet::BARS;
    }

  }  // namespace

  OverlayPainter::OverlayPainter(const render::Gpu& gpu,
                                 const std::filesystem::path& textures,
                                 render::Font font)
      : writer(gpu, std::move(font)) {
    sheets.reserve(FILES.size());
    for (const std::string_view file : FILES) {
      sheets.emplace_back(gpu, assets::WithoutBlack(assets::ReadPicture(
                                   assets::ReadFile(textures / file), file)));
    }
  }

  void OverlayPainter::Add(std::vector<render::FlatItem>& flats,
                           const Overlay& overlay, const PictureFrame& frame) {
    writer.SetScale(frame.scale);
    for (const SheetPart& part : overlay.pictures) {
      const float light = part.brightness;
      render::Rectangle to = part.to;
      to.left += frame.margin;
      to.right += frame.margin;
      flats.push_back({
          .texture = &sheets.at(static_cast<std::size_t>(part.sheet)),
          .from = part.from,
          .to = to,
          .tint = {.red = light, .green = light, .blue = light},
          .blend =
              Shines(part.sheet) ? render::Blend::ADD : render::Blend::COVER,
          .lean = part.lean,
      });
    }
    for (render::TextLine line : overlay.lines) {
      line.x += frame.margin;
      line.rim = render::RIM;
      writer.Add(flats, line);
    }
  }

  void OverlayPainter::Ready(const Overlay& later, const PictureFrame& frame) {
    std::vector<render::FlatItem> unused;
    Add(unused, later, frame);
  }

}  // namespace ace::app
