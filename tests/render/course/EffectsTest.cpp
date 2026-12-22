#include "Differences.hpp"
#include "PlayerFiles.hpp"
#include "assets/formats/Model.hpp"
#include "game/base/Ticks.hpp"
#include "render/course/Effects.hpp"
#include "render/course/Scenery.hpp"
#include "render/models/ModelLook.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using ace::assets::Model;
using ace::assets::ModelCorner;
using ace::assets::ModelTriangle;
using ace::assets::ReadModel;
using ace::math::Vector3;
using ace::render::Blend;
using ace::render::Color;
using ace::render::Effect;
using ace::render::EffectFrame;
using ace::render::FrameOf;
using ace::tests::Worst;

namespace {

  // The original's number and file for each effect.
  struct Known {
    Effect effect = Effect::BACKFIRE;
    std::string file;
  };
  std::map<int, Known> KnownEffects() {
    return {
        {0, {.effect = Effect::BACKFIRE, .file = "backfire.x"}},
        {1, {.effect = Effect::SPEED, .file = "speed.x"}},
        {2, {.effect = Effect::JUMP, .file = "jumpup.x"}},
        {3, {.effect = Effect::RAMP, .file = "special.x"}},
        {5, {.effect = Effect::RING, .file = "ring.x"}},
        {10, {.effect = Effect::SEARCHLIGHT, .file = "search.x"}},
    };
  }

  // How far apart two values are, as a part of the larger one but at least
  // of 1.
  float Apart(float a, float b) {
    return std::abs(a - b) / std::max({1.0f, std::abs(a), std::abs(b)});
  }

}  // namespace

TEST_CASE("an effect on the road grows and fades away") {
  const EffectFrame start = FrameOf(Effect::SPEED, 0.0f, 0.0f);
  CHECK(start.look.blend == Blend::ADD);
  CHECK(start.scale.x == 0.0f);
  CHECK(start.look.tint == Color{.red = 1.0f, .green = 1.0f, .blue = 1.0f});
  const EffectFrame half = FrameOf(Effect::SPEED, 0.5f, 0.0f);
  CHECK(half.scale == Vector3{.x = 40.0f, .y = -12.5f, .z = 75.0f});
  CHECK(half.look.tint.red == 0.75f);
  CHECK(FrameOf(Effect::SPEED, 1.0f, 0.0f).look.tint == Color{});
}

TEST_CASE("a flame shows more of its texture the less it pushes") {
  const auto texture = [](float progress, float u) {
    const EffectFrame frame = FrameOf(Effect::BACKFIRE, progress, 0.0f);
    return u * frame.look.scaleU + frame.look.moveU;
  };
  CHECK(texture(0.0f, 0.5f) == 0.5f);
  CHECK(std::abs(texture(0.0f, 1.0f) - (0.5f + 0.5f * 1.65f)) < 1.0e-6f);
  CHECK(std::abs(texture(3.5f, 1.0f) - (0.5f + 0.5f * 1.2125f)) < 1.0e-6f);
}

TEST_CASE("effects are the triangles the original draws") {
  // Made by the original's own code (analysis/phase2/tracer).
  std::istringstream lines(ace::assets::ReadTextFile(
      ace::tests::LocalPath("analysis/phase2/courses/effect_frames.txt")));
  const std::map<int, Known> knownEffects = KnownEffects();
  std::map<int, Model> models;
  const auto files = ace::tests::GameFiles(".x");
  for (const auto& [number, known] : knownEffects) {
    const std::vector<std::uint8_t>& content = files.at(known.file);
    models.emplace(
        number,
        ReadModel(std::string(content.begin(), content.end()), known.file));
  }

  float position = 0.0f;
  float texture = 0.0f;
  float color = 0.0f;
  std::size_t frames = 0;
  int number = 0;
  float progress = 0.0f;
  float time = 0.0f;
  std::size_t cornerCount = 0;
  while (lines >> std::dec >> number >> progress >> time >> cornerCount) {
    ++frames;
    const Known& known = knownEffects.at(number);
    const EffectFrame frame =
        FrameOf(known.effect, progress, time / ace::game::SCREEN_TIME_PER_TICK);
    const Model& model = models.at(number);
    REQUIRE(model.triangles.size() * 3 == cornerCount);
    for (const ModelTriangle& triangle : model.triangles) {
      for (const ModelCorner& corner : triangle.corners) {
        std::array<std::uint32_t, 6> words{};
        for (std::uint32_t& word : words) {
          lines >> std::hex >> word;
        }
        const auto real = [&](std::size_t i) {
          return std::bit_cast<float>(words.at(i));
        };
        const auto& [x, y, z] = corner.position;
        position = Worst({
            position,
            Apart(x * frame.scale.x + frame.move.x, real(0)),
            Apart(y * frame.scale.y + frame.move.y, real(1)),
            Apart(z * frame.scale.z + frame.move.z, real(2)),
        });
        // Where our model has the corner's texture.
        auto [ownU, ownV] = std::pair(corner.u, corner.v);
        if (ace::render::LookOfModel(known.file).swapsTexture) {
          std::swap(ownU, ownV);
        }
        texture = Worst({
            texture,
            Apart(ownU * frame.look.scaleU + frame.look.moveU, real(4)),
            Apart(ownV * frame.look.scaleV + frame.look.moveV, real(5)),
        });
        const auto part = [&](unsigned shift) {
          return static_cast<float>(words.at(3) >> shift & 0xFFU) / 255.0f;
        };
        const Color& tint = frame.look.tint;
        color = Worst({
            color,
            std::abs(tint.red - part(16)),
            std::abs(tint.green - part(8)),
            std::abs(tint.blue - part(0)),
        });
      }
    }
  }
  CHECK(frames == 50);
  INFO("position " << position << ", texture " << texture << ", color "
                   << color);
  CHECK(position < 1.0e-5f);
  CHECK(texture < 1.0e-5f);
  // The original cuts each color to a whole number from 0 to 255.
  CHECK(color <= 1.0f / 255.0f);
}
