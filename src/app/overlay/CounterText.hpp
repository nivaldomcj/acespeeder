#pragma once

#include "app/display/FrameRate.hpp"
#include "platform/input/TouchLayout.hpp"
#include "render/gpu/Gpu.hpp"
#include "render/gpu/Scene.hpp"
#include "render/text/Text.hpp"

#include <string>
#include <vector>

namespace ace::app {

  // The counter of pictures, in the window's upper left corner: over
  // everything, whatever is there, and also where the picture leaves the
  // window black. The Gpu must outlive it.
  class CounterText {
  public:
    explicit CounterText(const render::Gpu& gpu);

    // Over all that the scene has so far. window: in points; scale: how many
    // pixels one of them is. Returns the window's corner that the text takes,
    // as parts of the window.
    render::Rectangle AddTo(render::Scene& scene, const FrameRate::Pace& pace,
                            const platform::WindowShape& window, float scale);

    [[nodiscard]] static std::vector<std::string> LinesFor(
        const FrameRate::Pace& pace);

  private:
    render::TextWriter writer;
  };

}  // namespace ace::app
