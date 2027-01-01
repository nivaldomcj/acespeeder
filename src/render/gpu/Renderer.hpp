#pragma once

#include "assets/formats/Picture.hpp"
#include "render/gpu/Gpu.hpp"
#include "render/gpu/Scene.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>

namespace ace::render {

  // Triangles on the graphics processor. The Gpu must outlive it.
  class Mesh {
  public:
    // Takes three corners for each triangle, at least one triangle.
    Mesh(const Gpu& gpu, std::span<const Vertex> corners);

    // Around all of it.
    [[nodiscard]] const Ball& Around() const;
    [[nodiscard]] const Box& Bounds() const;
    [[nodiscard]] std::uint32_t CornerCount() const;

  private:
    friend class Renderer;
    friend class Glow;
    friend class ShadowMap;
    GpuBuffer buffer;
    std::uint32_t cornerCount = 0;
    Ball around;
    Box bounds;
  };

  // A picture on the graphics processor. The Gpu must outlive it.
  class Texture {
  public:
    enum class Sizes : std::uint8_t {
      ONE,
      // Also half of it, half of that and so on, for meshes far away, until
      // one side is a single pixel.
      ALL,
      // The same for a sheet of four by four pictures, only while each has
      // room enough not to run into the next.
      OF_SHEET,
    };

    Texture(const Gpu& gpu, const assets::Picture& picture,
            Sizes sizes = Sizes::ONE);

    // In pixels of the picture, also where the graphics processor has it
    // smaller because it takes none so large.
    [[nodiscard]] float Width() const;
    [[nodiscard]] float Height() const;

  private:
    friend class Renderer;
    friend class Glow;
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

  // What makes pictures smoother than the original's.
  struct Smoothing {
    // In how many places each pixel is looked at, for smooth edges: 1, 2
    // or 4, or what the graphics processor can do instead.
    int samples = 4;
    // Meshes far away show the smaller sizes of their textures, instead of
    // a few pixels of the largest one, which flicker.
    bool isSmoothFarAway = true;

    bool operator==(const Smoothing&) const = default;
  };

  // How many samples to take where a graphics processor can't do every
  // number: rather more than wanted than none.
  int NearestSamples(int wanted, const std::function<bool(int)>& canDo);

  // A picture that is drawn into and then not kept.
  struct Layer {
    GpuTexture texture;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1;
  };

  class Glow;
  class PassState;
  struct ShaderCode;
  class ShadowMap;

  // Draws scenes, into a window or into a picture in memory.
  class Renderer {
  public:
    // colorFormat is the window's. The Gpu must outlive the renderer.
    Renderer(const Gpu& gpu, SDL_GPUTextureFormat colorFormat,
             const Smoothing& smoothing = {});
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    Renderer(Renderer&&) = delete;
    Renderer& operator=(Renderer&&) = delete;

    // For the pictures from now on. Another number of samples takes a
    // moment. When it throws a RenderError, the number stays as it was, and
    // the same wish isn't tried again.
    void Set(const Smoothing& next);
    // As many as there really are.
    [[nodiscard]] int Samples() const;

    // Makes what a scene's shadows take (Scene::shadows). The first picture
    // with any does it otherwise, and it can take more than a second, once on
    // a computer: its system has to translate the shaders. Who wants none pays
    // nothing for them. Returns whether there can be any.
    bool ReadyShadows();
    // The same for the smear of what rushes past.
    bool ReadyRush();

    // Draws the scene over the whole target, whose format is colorFormat.
    void Draw(const Scene& scene, SDL_GPUCommandBuffer* commands,
              SDL_GPUTexture* target, std::uint32_t width,
              std::uint32_t height);

    // Draws the scene into a window, then waits until the screen can take
    // the next picture. Nothing is drawn while the window can't be seen:
    // then it returns false.
    bool DrawTo(GpuWindow& window, const Scene& scene);

  private:
    // The ways to draw, all for the same number of samples.
    struct Pipelines {
      GpuPipeline covering;
      GpuPipeline adding;
      // For what mirrors its surroundings.
      GpuPipeline mirroring;
      GpuPipeline wires;
      // For unlit meshes.
      GpuPipeline plainCovering;
      GpuPipeline plainAdding;
      GpuPipeline plainShading;
      GpuPipeline flatCovering;
      GpuPipeline flatAdding;
    };

    // For what shadows can fall on, of each kind of mesh.
    struct ShadowedPipelines {
      GpuPipeline lit;
      GpuPipeline mirroring;
      GpuPipeline plain;
    };

    [[nodiscard]] SDL_GPUSampleCount SamplesFor(int wanted) const;
    void Take(SDL_GPUSampleCount next);
    [[nodiscard]] GpuPipeline MakePipeline(const ShaderCode& vertex,
                                           const ShaderCode& fragment,
                                           Blend blend, bool wireframe = false,
                                           std::uint32_t textures = 1,
                                           std::uint32_t uniforms = 1) const;
    [[nodiscard]] Pipelines MakePipelines() const;
    [[nodiscard]] ShadowedPipelines MakeShadowedPipelines() const;
    bool FitRush(std::uint32_t width, std::uint32_t height);
    // Where a scene has a rush, over the area of the picture.
    void Smear(const Scene& scene, const Area& area,
               SDL_GPUCommandBuffer* commands, PassState& state);
    // All that a picture of this size needs.
    void FitLayers(std::uint32_t width, std::uint32_t height);
    [[nodiscard]] SDL_GPUGraphicsPipeline* PipelineFor(const Look& look,
                                                       bool isMirror,
                                                       bool isShadowed) const;
    // isRushing: whether what rushes past is smeared afterwards.
    void DrawItem(const SceneItem& item, const Scene& scene,
                  SDL_GPUCommandBuffer* commands, PassState& state,
                  bool isRushing = false);
    // What stands in front of the flat items, in its own light.
    void DrawFront(const Scene& scene, float aspect,
                   SDL_GPUCommandBuffer* commands, PassState& state);
    // width and height: of the screen the item is placed on, in its units.
    void DrawTop(const Scene& scene, std::uint32_t width, std::uint32_t height,
                 SDL_GPUCommandBuffer* commands, PassState& state, bool isOver);
    // isOver: whether it goes over a smeared picture, which has a pass of its
    // own.
    void DrawFlat(const FlatItem& item, float width, float height,
                  SDL_GPUCommandBuffer* commands, PassState& state,
                  bool isOver = false);

    const Gpu* gpu;
    SDL_GPUDevice* device;
    SDL_GPUTextureFormat colorFormat;
    Smoothing smoothing;
    SDL_GPUSampleCount samples;
    // None where it can't be made.
    std::unique_ptr<Glow> glow;
    Pipelines pipelines;
    // None until a scene has shadows, and where they can't be made.
    std::unique_ptr<ShadowMap> shadows;
    ShadowedPipelines shadowed;
    bool isWithoutShadows = false;
    // The picture before it is smeared (Scene::rush), and what does it.
    Layer unsmeared;
    GpuPipeline smearing;
    // For flat pictures over it, whose edges are smooth by themselves.
    GpuPipeline flatCoveringOver;
    GpuPipeline flatAddingOver;
    GpuSampler edgeSampler;
    bool isWithoutRush = false;
    // Reads only a texture's largest size.
    GpuSampler plainSampler;
    GpuSampler smoothSampler;
    // For meshes without a texture: one white pixel.
    Texture white;
    // As large as the last target.
    Layer depth;
    // With more than one sample: what is drawn, before the samples of each
    // pixel become one color.
    Layer sampled;
  };

  // Draws scenes into pictures in memory, without a window.
  class PictureRenderer {
  public:
    explicit PictureRenderer(const Gpu& gpu);

    void Set(const Smoothing& next);
    [[nodiscard]] int Samples() const;

    assets::Picture Draw(const Scene& scene, std::uint32_t width,
                         std::uint32_t height);

  private:
    SDL_GPUDevice* device;
    Renderer renderer;
  };

}  // namespace ace::render
