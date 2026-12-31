#include "game/player/Quality.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <functional>
#include <vector>

using ace::game::Graphics;
using ace::game::PresetOf;
using ace::game::PRESETS;
using ace::game::Quality;
using ace::game::QualityOf;
using ace::game::Shadows;
using ace::game::SpeedEffects;

TEST_CASE("the game starts with a preset") {
  CHECK(QualityOf(Graphics{}) == Quality::HIGH);
}

TEST_CASE("each preset is known by its graphics") {
  const auto preset = static_cast<Quality>(GENERATE(range(0, PRESETS)));
  CAPTURE(static_cast<int>(preset));
  CHECK(QualityOf(PresetOf(preset)) == preset);
}

TEST_CASE("the first preset is the look of 2005, and each other one ours") {
  CHECK(PresetOf(Quality::ORIGINAL) == Graphics{
                                           .surroundings = 0,
                                           .smoothing = 0,
                                           .glow = false,
                                           .enlargedTextures = false,
                                           .skyLight = false,
                                           .reflections = false,
                                           .shadows = Shadows::LEGACY,
                                           .speedEffects = SpeedEffects::OFF,
                                           .damageSmoke = false,
                                       });
  int smoothing = 0;
  Shadows shadows = Shadows::SOFT;
  for (const Quality preset :
       {Quality::LOW, Quality::MEDIUM, Quality::HIGH, Quality::ULTRA}) {
    const Graphics graphics = PresetOf(preset);
    CHECK(graphics.surroundings == 0);
    CHECK(graphics.enlargedTextures);
    CHECK(graphics.skyLight);
    CHECK(graphics.reflections);
    CHECK(graphics.damageSmoke);
    CHECK(graphics.glow == (preset != Quality::LOW));
    CHECK(graphics.speedEffects ==
          (preset == Quality::LOW ? SpeedEffects::OFF : SpeedEffects::SOFT));
    // Each asks for as much as the one before, or more.
    CHECK(graphics.smoothing >= smoothing);
    CHECK(graphics.shadows >= shadows);
    smoothing = graphics.smoothing;
    shadows = graphics.shadows;
  }
  CHECK(smoothing == 2);
  CHECK(shadows == Shadows::EVERYTHING);
}

TEST_CASE("any graphics option changed by hand makes them the player's own") {
  const auto preset = static_cast<Quality>(GENERATE(range(0, PRESETS)));
  CAPTURE(static_cast<int>(preset));
  const std::vector<std::function<void(Graphics&)>> changes{
      [](Graphics& graphics) { graphics.surroundings = 3; },
      [](Graphics& graphics) { graphics.glow = !graphics.glow; },
      [](Graphics& graphics) {
        graphics.enlargedTextures = !graphics.enlargedTextures;
      },
      [](Graphics& graphics) { graphics.skyLight = !graphics.skyLight; },
      [](Graphics& graphics) { graphics.reflections = !graphics.reflections; },
      [](Graphics& graphics) { graphics.shadows = Shadows::OFF; },
      [](Graphics& graphics) { graphics.speedEffects = SpeedEffects::STRONG; },
      [](Graphics& graphics) { graphics.damageSmoke = !graphics.damageSmoke; },
  };
  for (const auto& change : changes) {
    Graphics graphics = PresetOf(preset);
    change(graphics);
    CHECK(QualityOf(graphics) == Quality::CUSTOM);
  }
}

TEST_CASE("an option that turns one preset into another is that one") {
  Graphics graphics = PresetOf(Quality::HIGH);
  graphics.shadows = Shadows::SOFT;
  CHECK(QualityOf(graphics) == Quality::MEDIUM);
}
