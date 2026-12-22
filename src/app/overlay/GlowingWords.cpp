#include "app/overlay/GlowingWords.hpp"

#include <algorithm>
#include <cmath>

namespace ace::app {

  namespace {

    using Word = game::RaceScreen::Word;

    constexpr float MIDDLE = render::SCREEN_WIDTH / 2.0f;
    // At rest a word is twice as wide and twice as high as this.
    constexpr float WIDE = 240.0f;
    constexpr float HIGH = 40.0f;
    // A word is never brighter.
    constexpr float BRIGHT = 200.0f / 255.0f;

    constexpr float Squared(float value) {
      return value * value;
    }

    // Half as wide and high as it is, around its middle. One that is less
    // than 0 high stands on its head.
    struct Place {
      float x = MIDDLE;
      float y = 0.0f;
      float wide = WIDE;
      float high = HIGH;
      float brightness = BRIGHT;
    };

    render::Rectangle Around(const Place& place) {
      return {
          .left = place.x - place.wide,
          .top = place.y - place.high,
          .right = place.x + place.wide,
          .bottom = place.y + place.high,
      };
    }

    // Comes down from 2 to 1 on the way out.
    float Going(float progress) {
      return (2.0f - progress) * BRIGHT;
    }

    // Bright after a fifth of the way.
    float ComingFast(float progress) {
      return std::min(progress * 5.0f, 1.0f) * BRIGHT;
    }

    // Shrinks from the right in a bow, and blows up to the sides.
    Place Start(float progress) {
      if (progress < 1.0f) {
        const float left = 1.0f - progress;
        return {
            .x = MIDDLE - left * std::sin(left * -4.0f) * 600.0f,
            .y = 240.0f,
            .wide = WIDE + Squared(left) * 1000.0f,
            .high = HIGH - Squared(left) * 45.0f,
            .brightness = ComingFast(progress),
        };
      }
      const float gone = 1.0f - Squared(2.0f - progress);
      return {
          .y = 240.0f - (progress - 1.0f) * 60.0f,
          .wide = WIDE + gone * 960.0f,
          .high = HIGH - gone * HIGH,
          .brightness = Going(progress),
      };
    }

    // Shrinks from a line across the screen, going up, and fades.
    Place Failure(float progress) {
      constexpr float Y = 120.0f;
      if (progress >= 1.0f) {
        return {.y = Y, .brightness = Going(progress)};
      }
      const float left = Squared(1.0f - progress);
      return {
          .y = Y + left * 230.0f,
          .wide = WIDE + left * 1000.0f,
          .high = HIGH - left * 45.0f,
          .brightness = ComingFast(progress),
      };
    }

    // Falls in from above and flies at the player.
    Place Goal(float progress) {
      constexpr float Y = 240.0f;
      if (progress < 1.0f) {
        const float left = Squared(1.0f - progress);
        return {
            .y = Y - left * 300.0f,
            .high = HIGH + left * 160.0f,
            .brightness = progress * BRIGHT,
        };
      }
      const float gone = progress - 1.0f;
      return {
          .y = Y,
          .wide = WIDE + gone * 2400.0f,
          .high = HIGH + gone * 400.0f,
          .brightness = Going(progress),
      };
    }

    // Shrinks to its place and fades.
    Place GameOver(float progress) {
      constexpr float Y = 100.0f;
      if (progress >= 1.0f) {
        return {.y = Y, .brightness = Going(progress)};
      }
      const float left = Squared(1.0f - progress);
      return {
          .y = Y + left * 140.0f,
          .wide = WIDE + left * 720.0f,
          .high = HIGH + left * 120.0f,
          .brightness = progress * BRIGHT,
      };
    }

    // Goes by from the right to the left, far too large, and comes back to
    // its place.
    Place Congratulation(float progress, float margin) {
      constexpr float Y = 140.0f;
      if (progress >= 1.0f) {
        return {.y = Y, .brightness = Going(progress)};
      }
      const float size =
          std::cos(std::max(progress - 0.25f, 0.0f) * 2.0933333f);
      const float near = 1.0f - std::max(progress - 0.2f, 0.0f) * 1.25f;
      return {
          .x = MIDDLE + std::cos(progress * 3.14f) * near * (1760.0f + margin),
          .y = Y + std::min(2.0f - 2.0f * progress, 1.0f) * 100.0f,
          .wide = WIDE + size * 1200.0f,
          .high = HIGH + size * 200.0f,
      };
    }

    Place PlaceOf(Word word, float progress, float margin) {
      switch (word) {
        case Word::START:
          return Start(progress);
        case Word::COURSE_OUT:
        case Word::TIME_OUT:
        case Word::POWER_DOWN:
          return Failure(progress);
        case Word::GOAL:
          return Goal(progress);
        case Word::GAME_OVER:
          return GameOver(progress);
        case Word::CONGRATULATION:
          return Congratulation(progress, margin);
      }
    }

    // In the upper half of its picture.
    constexpr render::Rectangle NAME{.right = 256.0f, .bottom = 128.0f};

  }  // namespace

  SheetPart BigWord(const game::RaceScreen::Message& message, float margin) {
    // Two by four words in a square picture; the last one takes two places.
    constexpr float WIDTH = 128.0f;
    constexpr float HEIGHT = 64.0f;
    const int number = static_cast<int>(message.word);
    const float left = static_cast<float>(number % 2) * WIDTH;
    const int row = number / 2;
    const float top = static_cast<float>(row) * HEIGHT;
    const float places = message.word == Word::CONGRATULATION ? 2.0f : 1.0f;
    const Place place =
        PlaceOf(message.word, std::clamp(message.progress, 0.0f, 2.0f), margin);
    return {
        .sheet = Sheet::WORDS,
        .from =
            {
                .left = left,
                .top = top,
                .right = left + places * WIDTH,
                .bottom = top + HEIGHT,
            },
        .to = Around(place),
        .brightness = place.brightness,
    };
  }

  SheetPart TitleName(float progress) {
    // It comes from below, and never stops growing and shrinking sideways.
    const float left = std::max(1.0f - progress, 0.0f);
    const float wide = std::cos(progress * 7.0f) * 50.0f + 275.0f;
    return {
        .sheet = Sheet::NAME,
        .from = NAME,
        .to =
            {
                .left = MIDDLE - wide,
                .top = 80.0f,
                .right = MIDDLE + wide,
                .bottom = 160.0f + left * left * left * 120.0f,
            },
        .brightness = std::min(progress, 1.0f),
    };
  }

  SheetPart DemoName(float progress) {
    constexpr float ARRIVED = 0.8f;
    constexpr float SIZE = 1.2f;
    const float left = std::max(1.0f - progress / ARRIVED, 0.0f);
    const float size = SIZE + Squared(left) * 8.8f;
    return {
        .sheet = Sheet::NAME,
        .from = NAME,
        .to = Around({
            .y = 240.0f,
            .wide = WIDE * size,
            .high = HIGH * size,
        }),
        .brightness = progress < ARRIVED ? progress / ARRIVED
                                         : 1.0f - (progress - ARRIVED) * 5.0f,
    };
  }

  SheetPart MachineBar(int bar, float value) {
    constexpr float LEFT = 385.0f;
    const float top = 300.0f + static_cast<float>(bar) * 20.0f;
    return {
        .sheet = Sheet::BARS,
        .from =
            {
                .left = 12.8f,
                .top = 64.0f,
                .right = 243.2f,
                .bottom = 128.0f,
            },
        .to =
            {
                .left = LEFT,
                .top = top,
                .right = LEFT + std::trunc(value * 60.0f + 40.0f),
                .bottom = top + 16.0f,
            },
        .lean = 5.0f,
    };
  }

}  // namespace ace::app
