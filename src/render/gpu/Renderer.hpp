#pragma once

#include "assets/formats/Picture.hpp"
#include "render/gpu/Gpu.hpp"
#include "render/gpu/Scene.hpp"

#include <cstdint>
#include <optional>
#include <span>

namespace ace::render {

  // Triangles on the graphics processor. The Gpu must outlive it.
  class Mesh {
  public:
    // Takes three corners for each triangle, at least one triangle.
    Mesh(const Gpu& gpu, std::span<const Vertex> corners);

  private:
    friend class Renderer;
    GpuBuffer buffer;
    std::uint32_t cornerCount = 0;
  };

  // A picture on the graphics processor. The Gpu must outlive it.
  class Texture {
  public:
    Texture(const Gpu& gpu, const assets::Picture& picture);

    // In pixels.
    [[nodiscard]] float Width() const;
    [[nodiscard]] float Height() const;

  private:
    friend class Renderer;
    GpuTexture texture;
    float width = 0.0f;
    float height = 0.0f;
  };

  // A part of a window or a picture, in pixels.
  struct Area {
    std::uint32_t left = 0;
    std::uint32_t top = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    bool operator==(const Area&) const = default;
  };

  // Where a picture of this shape goes (Scene::aspect).
  Area AreaOf(std::optional<float> aspect, std::uint32_t width,
              std::uint32_t height);

  // The pixels of a unit where flat pictures go into that area.
  PixelScale PixelScaleOf(const Area& area, float aspect);

  // Draws scenes, into a window or into a picture in memory.
  class Renderer {
  public:
    // colorFormat is the window's. The Gpu must outlive the renderer.
    Renderer(const Gpu& gpu, SDL_GPUTextureFormat colorFormat);

    // Draws the scene over the whole target, whose format is colorFormat.
    void Draw(const Scene& scene, SDL_GPUCommandBuffer* commands,
              SDL_GPUTexture* target, std::uint32_t width,
              std::uint32_t height);

    // Draws the scene into a window, then waits until the screen can take
    // the next picture. Nothing is drawn while the window can't be seen.
    void DrawTo(GpuWindow& window, const Scene& scene);

  private:
    GpuPipeline MakePipeline(SDL_GPUShader* vertexShader,
                             SDL_GPUShader* fragmentShader, Blend blend,
                             bool wireframe) const;
    [[nodiscard]] GpuPipeline MakeFlatPipeline(Blend blend) const;
    void DrawItem(const SceneItem& item, const Scene& scene, float aspect,
                  SDL_GPUCommandBuffer* commands, SDL_GPURenderPass* pass);
    // width and height: of the screen the item is placed on, in its units.
    void DrawFlat(const FlatItem& item, float width, float height,
                  SDL_GPUCommandBuffer* commands, SDL_GPURenderPass* pass);

    SDL_GPUDevice* device;
    SDL_GPUTextureFormat colorFormat;
    GpuPipeline covering;
    GpuPipeline adding;
    GpuPipeline wires;
    GpuPipeline flatCovering;
    GpuPipeline flatAdding;
    GpuSampler sampler;
    // For meshes without a texture: one white pixel.
    Texture white;
    // As large as the last target.
    GpuTexture depth;
    std::uint32_t depthWidth = 0;
    std::uint32_t depthHeight = 0;
  };

  // Draws scenes into pictures in memory, without a window.
  class PictureRenderer {
  public:
    explicit PictureRenderer(const Gpu& gpu);

    assets::Picture Draw(const Scene& scene, std::uint32_t width,
                         std::uint32_t height);

  private:
    SDL_GPUDevice* device;
    Renderer renderer;
  };

}  // namespace ace::render
