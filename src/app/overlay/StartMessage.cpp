#include "app/overlay/StartMessage.hpp"

#include "render/text/VgaFont.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

namespace ace::app {

  namespace {

    // The dots that come one by one.
    constexpr std::size_t DOTS = 3;

    std::string WithoutDots(std::string text) {
      while (text.ends_with('.')) {
        text.pop_back();
      }
      return text;
    }

  }  // namespace

  StartMessage::StartMessage(const render::Gpu& gpu,
                             const assets::GameText& texts)
      : writer(gpu, render::LoadVgaFont()),
        first(texts.Get(assets::Text::START_LOADING)),
        second(WithoutDots(texts.Get(assets::Text::START_WAIT))) {}

  render::Scene StartMessage::Draw(const PictureFrame& frame,
                                   std::uint64_t shown) {
    // Where the original's first line starts, in units.
    constexpr float LEFT = 16.0f;
    constexpr float TOP = 16.0f;
    // A row of text, in the font's own pixels.
    constexpr float ROW = 16.0f;
    constexpr render::Color GREEN{.green = 1.0f};
    const render::PixelScale& scale = frame.scale;
    render::Scene scene{.aspect = frame.aspect};
    // A window with no height shows nothing.
    if (scale.across <= 0.0f || scale.down <= 0.0f) {
      return scene;
    }
    // A whole number of the screen's pixels for each of the font's, so that
    // its letters stay sharp: one at 640 x 480, as on a VGA card.
    const float pixel = std::max(1.0f, std::round(scale.down));
    const float row = ROW * pixel / scale.down;
    const float left =
        LEFT + frame.margin + frame.room.Left(TOP, TOP + 2 * row);
    writer.SetScale(scale);
    const auto add = [&](const std::string& text, float y) {
      writer.Add(scene.flats, {
                                  .text = text,
                                  .x = left,
                                  .y = y,
                                  // Half the cell, which is one row.
                                  .size = row / 2.0f,
                                  .color = GREEN,
                                  .isSlanted = false,
                              });
    };
    // On a whole pixel first, so that the second line is a whole row of
    // them lower, which rounding TOP + row could miss by one.
    const float top = std::round(TOP * scale.down);
    add(first, top / scale.down);
    // None at first, then one more in each quarter of the time shown.
    const auto dots = static_cast<std::size_t>(
        std::min<std::uint64_t>(DOTS, shown / (SHOWN_FOR / (DOTS + 1))));
    add(second + std::string(dots, '.'), (top + ROW * pixel) / scale.down);
    return scene;
  }

}  // namespace ace::app
