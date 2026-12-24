#include "app/overlay/CounterText.hpp"

#include "render/text/Rim.hpp"
#include "render/text/TekturFont.hpp"

#include <algorithm>
#include <format>

namespace ace::app {

  CounterText::CounterText(const render::Gpu& gpu)
      : writer(gpu, render::LoadTekturFont()) {}

  render::Rectangle CounterText::AddTo(render::Scene& scene,
                                       const FrameRate::Pace& pace,
                                       const platform::WindowShape& window,
                                       float scale) {
    // As large as the words of a picture that fits into the window.
    const float unit = std::min(window.width / render::SCREEN_WIDTH,
                                window.height / render::SCREEN_HEIGHT) *
                       scale;
    if (unit <= 0.0f) {
      return {};
    }
    // Another size lets go of the last one's letters.
    writer.SetScale({.across = unit, .down = unit});
    constexpr float SIZE = 8.0f;
    constexpr float LEFT = 6.0f;
    // In points. Not every phone tells of its screen's round corners.
    constexpr float CORNER = 14.0f;
    constexpr float TOP = 2.0f;
    constexpr float ROW = 12.0f;
    const float hidden = std::max(window.left - platform::SPARE_EDGE, 0.0f);
    const float x =
        std::max(hidden * scale / unit + LEFT, CORNER * scale / unit);
    float y = window.top * scale / unit + TOP;
    std::vector<render::FlatItem> letters;
    for (const std::string& text : LinesFor(pace)) {
      writer.Add(letters, {
                              .text = text,
                              .x = x,
                              .y = y,
                              .size = SIZE,
                              .isSlanted = false,
                              .rim = render::RIM,
                          });
      y += ROW;
    }
    render::Rectangle covered;
    for (render::FlatItem& letter : letters) {
      // The scene's top is in pixels.
      letter.to.left *= unit;
      letter.to.top *= unit;
      letter.to.right *= unit;
      letter.to.bottom *= unit;
      covered.right = std::max(covered.right, letter.to.right);
      covered.bottom = std::max(covered.bottom, letter.to.bottom);
      scene.top.push_back(letter);
    }
    covered.right /= window.width * scale;
    covered.bottom /= window.height * scale;
    return covered;
  }

  std::vector<std::string> CounterText::LinesFor(const FrameRate::Pace& pace) {
    return {
        std::format("FrameRate: {}", pace.rate),
        std::format("FrameTime: {:.1f}ms", pace.slowest),
    };
  }

}  // namespace ace::app
