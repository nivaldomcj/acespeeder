#pragma once

#include "render/gpu/Gpu.hpp"
#include "render/gpu/GpuParts.hpp"
#include "render/gpu/Renderer.hpp"
#include "render/gpu/Scene.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace ace::render {

  // The shadows that a scene's casters throw (Scene::shadows). Before the
  // scene itself, the casters are drawn as the light sees them, into pictures
  // that keep only how far away they are; whatever is farther from the light
  // lies in their shadow. The first picture shows a little around the viewer,
  // and so finely, the next ones more. The Gpu must outlive it.
  class ShadowMap {
  public:
    explicit ShadowMap(const Gpu& gpu);

    // Draws the pictures, before the scene's own pass begins, and gives that
    // pass's shaders what they need of them. The scene has shadows.
    void Prepare(const Scene& scene, SDL_GPUCommandBuffer* commands);

    // Gives the pictures' memory back, as the scene has no shadows.
    void Rest();

    // Where shadows may fall on an item, from the viewer along the light's
    // axes: first to the right and then up, from the first two numbers to the
    // last two, and no farther along the light than that.
    struct Place {
      Float4 within;
      float farthest = 0.0f;
    };
    // None if none can reach it: then it isn't worth the shaders that look for
    // them.
    [[nodiscard]] std::optional<Place> PlaceOn(const SceneItem& item) const;

    // Lets the pass's fragment shader read the pictures as its texture of
    // this number.
    void Read(SDL_GPURenderPass* pass, std::uint32_t number) const;

  private:
    static constexpr std::size_t MOST_PARTS = 3;

    // What Scene.frag.hlsl calls Shadows.
    struct Uniforms {
      Float4 right;
      Float4 up;
      Float4 ahead;
      Float4 left;
      std::array<Float4, MOST_PARTS> parts;
    };

    struct Thrower {
      Caster caster;
      Ball ball;
    };

    void Arrange(const Scene& scene, const ThrownShadows& shadows);
    void DrawPart(std::size_t part, SDL_GPUCommandBuffer* commands,
                  SDL_GPURenderPass* pass) const;

    SDL_GPUDevice* device;
    GpuPipeline pipeline;
    // Says how many of four pixels are nearer to the light than a place.
    GpuSampler sampler;
    Layer depths;
    // The scene's now: the light's axes, the viewer, and what is in its way.
    Uniforms uniforms{};
    std::size_t parts = 0;
    math::Orientation light;
    math::Vector3 viewer;
    std::vector<Thrower> throwers;
    // The pixels for which there was no memory: so many aren't asked for
    // again, but fewer are.
    std::uint32_t tooMany = std::numeric_limits<std::uint32_t>::max();
  };

}  // namespace ace::render
