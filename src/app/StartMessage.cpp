#include "app/StartMessage.hpp"

#include "app/GameFont.hpp"
#include "app/ScreenPictures.hpp"
#include "assets/Files.hpp"
#include "platform/SystemFont.hpp"

namespace ace::app {

  namespace {

    render::Font LoadPlainFont(const std::filesystem::path& data) {
      const auto arial = platform::SystemFont(platform::FontName::ARIAL);
      return arial ? render::Font(assets::ReadFile(*arial), "Arial")
                   : LoadGameFont(data);
    }

  }  // namespace

  StartMessage::StartMessage(const render::Gpu& gpu,
                             const std::filesystem::path& data,
                             const assets::GameText& texts)
      : writer(gpu, LoadPlainFont(data)),
        first(texts.Get(assets::Text::START_LOADING)),
        second(texts.Get(assets::Text::START_WAIT)) {}

  render::Scene StartMessage::Draw(float scale) {
    constexpr float LEFT = 16.0f;
    constexpr float SIZE = 10.0f;
    constexpr render::Color GREEN{.green = 1.0f};
    render::Scene scene{.aspect = ScreenPictures::ASPECT};
    writer.SetScale(scale);
    const auto add = [&](const std::string& text, float y) {
      writer.Add(scene.flats, {
                                  .text = text,
                                  .x = LEFT,
                                  .y = y,
                                  .size = SIZE,
                                  .color = GREEN,
                                  .isSlanted = false,
                              });
    };
    add(first, 16.0f);
    add(second, 40.0f);
    return scene;
  }

}  // namespace ace::app
