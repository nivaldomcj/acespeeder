#include "viewer/views/Controls.hpp"

#include <algorithm>
#include <utility>

namespace ace::viewer {

  Choice TexturesChoice(const Models& models, const ShownLook& look,
                        std::function<void(const ShownLook&)> show) {
    std::vector<std::string> options{"Original"};
    if (models.HasEnlarged()) {
      options.emplace_back("Enlarged");
    }
    return {
        .name = "Textures",
        .options = std::move(options),
        // As render::TextureSet counts them.
        .picked = static_cast<std::size_t>(look.textures),
        .set =
            [look, show = std::move(show)](std::size_t picked) {
              ShownLook next = look;
              next.textures = static_cast<render::TextureSet>(picked);
              show(next);
            },
    };
  }

  ControlGroup TimeGroup(float& ticks, bool& isRunning) {
    // Half a minute. Time itself goes on after it.
    constexpr float LONGEST = 1000.0f;
    return {
        .name = "Time",
        .controls =
            {
                Switch{
                    .name = "Time runs",
                    .isOn = isRunning,
                    .set = [&isRunning](bool isOn) { isRunning = isOn; },
                },
                Slider{
                    .name = "Ticks",
                    .value = ticks,
                    .high = LONGEST,
                    .digits = 1,
                    .set =
                        [&ticks, &isRunning](float value) {
                          ticks = std::max(value, 0.0f);
                          isRunning = false;
                        },
                },
            },
    };
  }

}  // namespace ace::viewer
