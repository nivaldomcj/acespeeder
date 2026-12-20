#include "app/TouchButtons.hpp"

#include "assets/Picture.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <variant>

namespace ace::app {

  namespace {

    using game::MenuScreen;
    using game::RaceScreen;
    using platform::Touches;
    using Button = platform::Touches::Button;

    struct Point {
      float x = 0.0f;
      float y = 0.0f;
    };

    // A straight line of a button's sign. The button is 100 wide and high.
    struct Stroke {
      Point from;
      Point to;
    };

    float DistanceTo(const Stroke& stroke, const Point& point) {
      const Point along{
          .x = stroke.to.x - stroke.from.x,
          .y = stroke.to.y - stroke.from.y,
      };
      const Point off{
          .x = point.x - stroke.from.x,
          .y = point.y - stroke.from.y,
      };
      const float length = along.x * along.x + along.y * along.y;
      const float part =
          std::clamp((off.x * along.x + off.y * along.y) / length, 0.0f, 1.0f);
      return std::hypot(off.x - part * along.x, off.y - part * along.y);
    }

    std::span<const Stroke> SignOf(Button button) {
      static constexpr std::array TO_THE_LEFT{
          Stroke{.from = {.x = 58, .y = 28}, .to = {.x = 36, .y = 50}},
          Stroke{.from = {.x = 36, .y = 50}, .to = {.x = 58, .y = 72}},
      };
      static constexpr std::array TO_THE_RIGHT{
          Stroke{.from = {.x = 42, .y = 28}, .to = {.x = 64, .y = 50}},
          Stroke{.from = {.x = 64, .y = 50}, .to = {.x = 42, .y = 72}},
      };
      static constexpr std::array AHEAD{
          Stroke{.from = {.x = 30, .y = 50}, .to = {.x = 50, .y = 30}},
          Stroke{.from = {.x = 50, .y = 30}, .to = {.x = 70, .y = 50}},
          Stroke{.from = {.x = 30, .y = 70}, .to = {.x = 50, .y = 50}},
          Stroke{.from = {.x = 50, .y = 50}, .to = {.x = 70, .y = 70}},
      };
      static constexpr std::array TWO_BARS{
          Stroke{.from = {.x = 40, .y = 33}, .to = {.x = 40, .y = 67}},
          Stroke{.from = {.x = 60, .y = 33}, .to = {.x = 60, .y = 67}},
      };
      // A camera: its box, and the lens in front.
      static constexpr std::array CAMERA{
          Stroke{.from = {.x = 26, .y = 36}, .to = {.x = 58, .y = 36}},
          Stroke{.from = {.x = 58, .y = 36}, .to = {.x = 58, .y = 64}},
          Stroke{.from = {.x = 58, .y = 64}, .to = {.x = 26, .y = 64}},
          Stroke{.from = {.x = 26, .y = 64}, .to = {.x = 26, .y = 36}},
          Stroke{.from = {.x = 58, .y = 50}, .to = {.x = 76, .y = 38}},
          Stroke{.from = {.x = 76, .y = 38}, .to = {.x = 76, .y = 62}},
          Stroke{.from = {.x = 76, .y = 62}, .to = {.x = 58, .y = 50}},
      };
      static constexpr std::array ARROW_BACK{
          Stroke{.from = {.x = 70, .y = 50}, .to = {.x = 31, .y = 50}},
          Stroke{.from = {.x = 31, .y = 50}, .to = {.x = 47, .y = 34}},
          Stroke{.from = {.x = 31, .y = 50}, .to = {.x = 47, .y = 66}},
      };
      switch (button) {
        case Button::STEER_LEFT:
          return TO_THE_LEFT;
        case Button::STEER_RIGHT:
          return TO_THE_RIGHT;
        case Button::PUSH:
          return AHEAD;
        case Button::PAUSE:
          return TWO_BARS;
        case Button::VIEW:
          return CAMERA;
        case Button::BACK:
          break;
      }
      return ARROW_BACK;
    }

    // A round button with its sign: white on a dark ground that lets the
    // game through, and brighter while it is held.
    assets::Picture DrawButton(Button button, bool isHeld, int size) {
      constexpr float RADIUS = 48.0f;
      constexpr float RING = 1.5f;
      constexpr float THICK = 3.5f;
      const float ground = isHeld ? 0.45f : 0.3f;
      // How white that ground is.
      const float groundColor = isHeld ? 0.8f : 0.0f;
      const float ring = isHeld ? 1.0f : 0.55f;
      const float sign = isHeld ? 1.0f : 0.85f;

      const auto side = static_cast<std::size_t>(size);
      const float unit = 100.0f / static_cast<float>(size);
      // How much of a pixel lies inside an edge this far outside its middle.
      const auto inside = [unit](float outside) {
        return std::clamp(0.5f - outside / unit, 0.0f, 1.0f);
      };
      assets::Picture picture{.width = side, .height = side, .pixels = {}};
      picture.pixels.reserve(side * side * assets::Picture::BYTES_PER_PIXEL);
      for (std::size_t y = 0; y < side; ++y) {
        for (std::size_t x = 0; x < side; ++x) {
          const Point point{
              .x = (static_cast<float>(x) + 0.5f) * unit,
              .y = (static_cast<float>(y) + 0.5f) * unit,
          };
          const float off = std::hypot(point.x - 50.0f, point.y - 50.0f);
          float nearest = std::numeric_limits<float>::max();
          for (const Stroke& stroke : SignOf(button)) {
            nearest = std::min(nearest, DistanceTo(stroke, point));
          }
          const float white =
              std::max(ring * inside(std::abs(off - RADIUS) - RING),
                       sign * inside(nearest - THICK));
          const float under = ground * inside(off - RADIUS);
          // White over the ground.
          const float covers = white + under * (1.0f - white);
          const float color = white + under * groundColor * (1.0f - white);
          const auto byte = [](float part) {
            return static_cast<std::uint8_t>(std::lround(part * 255.0f));
          };
          picture.pixels.insert(
              picture.pixels.end(),
              {byte(color), byte(color), byte(color), byte(covers)});
        }
      }
      return picture;
    }

  }  // namespace

  Touches::Use TouchUseOf(const game::Game& game) {
    if (const auto* const menu =
            std::get_if<MenuScreen>(&game.CurrentScreen())) {
      const MenuScreen::Page page = menu->CurrentPage();
      return {
          .goesBack = page == MenuScreen::Page::MODES ||
                      page == MenuScreen::Page::MACHINES ||
                      page == MenuScreen::Page::STAGES ||
                      page == MenuScreen::Page::COURSES ||
                      page == MenuScreen::Page::SETTINGS,
      };
    }
    const auto* const race = std::get_if<RaceScreen>(&game.CurrentScreen());
    if (race == nullptr || game.Setup().mode == game::RaceMode::REPLAY) {
      return {};
    }
    const bool isRacing = race->CurrentPhase() == RaceScreen::Phase::RACE;
    constexpr std::array VIEWS{
        game::Control::VIEW_1,
        game::Control::VIEW_2,
        game::Control::VIEW_3,
        game::Control::VIEW_4,
    };
    return {
        .isDriving = isRacing || race->IsFlyingBy(),
        .canPause = isRacing,
        .nextView = VIEWS.at(static_cast<std::size_t>(race->PickedView() + 1) %
                             VIEWS.size()),
    };
  }

  bool HasWayBack(const game::Game& game) {
    if (const auto* const menu =
            std::get_if<MenuScreen>(&game.CurrentScreen())) {
      return menu->CurrentPage() != MenuScreen::Page::INTRO &&
             menu->CurrentPage() != MenuScreen::Page::TITLE;
    }
    return std::holds_alternative<RaceScreen>(game.CurrentScreen());
  }

  TouchButtons::TouchButtons(const render::Gpu& gpu) : gpu(&gpu) {}

  void TouchButtons::AddTo(render::Scene& scene, const Touches& touches,
                           float scale) {
    // All buttons, held and not, in the sizes of one window.
    constexpr std::size_t MOST = 12;
    for (const Touches::Shown& shown : touches.ShownButtons()) {
      const Key key{
          .button = shown.button,
          .isHeld = shown.isHeld,
          .size = std::max(static_cast<int>(shown.place.size * scale), 1),
      };
      auto found = textures.find(key);
      if (found == textures.end()) {
        if (textures.size() >= MOST) {
          // The window has changed: none of the old ones are needed, but
          // this scene may show some of them already.
          std::erase_if(textures, [&](const auto& kept) {
            return kept.first.button == key.button;
          });
        }
        found = textures
                    .emplace(key, render::Texture(
                                      *gpu, DrawButton(key.button, key.isHeld,
                                                       key.size)))
                    .first;
      }
      const auto side = static_cast<float>(key.size);
      const float left = std::round(shown.place.left * scale);
      const float top = std::round(shown.place.top * scale);
      scene.top.push_back({
          .texture = &found->second,
          .from = {.right = side, .bottom = side},
          .to =
              {
                  .left = left,
                  .top = top,
                  .right = left + side,
                  .bottom = top + side,
              },
      });
    }
  }

}  // namespace ace::app
