#pragma once

#include "render/gpu/Gpu.hpp"
#include "render/gpu/Renderer.hpp"
#include "render/gpu/Scene.hpp"
#include "render/gpu/ScreenCells.hpp"

#include <vector>

namespace ace::render {

  // The soft light around what shines in a scene (Look::glow). What shines
  // is drawn once more into a small picture of its own, where all else is
  // black and hides it as in the scene. That is blurred and added to the
  // scene's picture. The small one is as high for every screen, so the glow
  // is as wide on each, and costs a large one little more than a small one.
  // A pass costs the processor as much as a dozen meshes, so there are only
  // three of them. The Gpu must outlive it.
  class Glow {
  public:
    explicit Glow(const Gpu& gpu);

    // What the scene's own meshes are drawn with.
    struct Reading {
      // For meshes without a texture.
      const Texture* white = nullptr;
      SDL_GPUSampler* sampler = nullptr;
    };

    // Draws and blurs it, before the scene's own pass begins. area: where
    // the scene goes. Returns whether there is any glow in sight.
    bool Prepare(const Scene& scene, const Area& area, const Reading& reading,
                 SDL_GPUCommandBuffer* commands);

    // Adds it to the pass, whose viewport is that area. pipeline: the one
    // that adds flat pictures there.
    void AddTo(PassState& state, SDL_GPUCommandBuffer* commands,
               SDL_GPUGraphicsPipeline* pipeline) const;

  private:
    struct Shining {
      const SceneItem* item = nullptr;
      float glow = 0.0f;
    };

    // Finds what shines, what may hide it, and how far it reaches.
    void Sort(const Scene& scene, float aspect);
    void FitLayers(const Area& area);
    void DrawShining(const Scene& scene, float aspect, const Reading& reading,
                     SDL_GPUCommandBuffer* commands) const;
    void Blur(SDL_GPUCommandBuffer* commands) const;

    SDL_GPUDevice* device;
    GpuPipeline covering;
    GpuPipeline adding;
    GpuPipeline blurringAcross;
    GpuPipeline blurringDown;
    // Doesn't go around to the other side past an edge.
    GpuSampler sampler;
    Layer depth;
    Layer shining;
    Layer blurredAcross;
    Layer blurred;
    // What is in the scene now.
    std::vector<Shining> shines;
    std::vector<const SceneItem*> hides;
    // Where its glow reaches: only there it is added.
    ScreenCells cells;
    // When there was no memory for it: then there is none any more.
    bool isMissing = false;
  };

}  // namespace ace::render
