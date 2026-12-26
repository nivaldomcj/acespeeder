#pragma once

#include "render/gpu/Gpu.hpp"
#include "render/gpu/Renderer.hpp"
#include "render/gpu/Scene.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

// What the renderer and its glow are both made of.
namespace ace::render {

  constexpr SDL_GPUTextureFormat DEPTH_FORMAT = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;

  // Throws a RenderError when SDL gave nothing.
  template <typename Handle>
  Handle Checked(Handle handle, const char* what) {
    if (!handle) {
      throw RenderError(what);
    }
    return handle;
  }

  // The same for what only says whether it worked.
  inline void Check(bool worked, const char* what) {
    if (!worked) {
      throw RenderError(what);
    }
  }

  using Float4 = std::array<float, 4>;
  // By rows; a vector stands to its left.
  using Matrix4 = std::array<Float4, 4>;

  // What Scene.vert.hlsl calls Object.
  struct ObjectUniforms {
    Matrix4 toWorld;
    Float4 specular;
    Float4 emissive;
    Float4 tint;
    Float4 texturePlace;
    Float4 lit;
  };

  // What it calls Light.
  struct LightUniforms {
    Float4 above;
    Float4 around;
    Float4 below;
    Float4 color;
    Float4 direction;
  };

  // What it calls View: pushed once for each pass, to a slot of its own.
  struct ViewUniforms {
    Matrix4 toClip;
    Float4 viewer;
    LightUniforms light;
    LightUniforms skyLight;
  };
  constexpr std::uint32_t VIEW_SLOT = 1;

  // What Flat.vert.hlsl calls Place.
  struct FlatPlaceUniforms {
    Float4 to;
    Float4 from;
    Float4 lean;
  };

  // What Flat.frag.hlsl calls Look.
  struct FlatLookUniforms {
    Float4 tint;
    Float4 bounds;
  };

  Float4 With(const math::Vector3& vector, float fourth = 0.0f);
  Float4 With(const Color& color, float fourth = 0.0f);

  ObjectUniforms ObjectUniformsOf(const SceneItem& item);
  // aspect: how many times wider than high the picture is. light: the one for
  // what is lit.
  ViewUniforms ViewUniformsOf(const Scene& scene, float aspect,
                              const Light& light);

  // Around a mesh, or an item's, where it stands.
  Ball BallAround(const Mesh& mesh, const Placement& placement);
  Ball BallAround(const SceneItem& item);

  // How a mesh fades into the fog: where that starts and ends, and its kind,
  // as Scene.frag.hlsl wants them.
  Float4 FogUniformsOf(const Look& look);

  // A shader as compiled for each graphics system.
  struct ShaderCode {
    std::string_view metal;
    std::span<const std::uint32_t> vulkan;
    std::span<const std::uint32_t> direct3d;
  };

  GpuShader MakeShader(SDL_GPUDevice* device, const ShaderCode& code,
                       SDL_GPUShaderStage stage, std::uint32_t samplers,
                       std::uint32_t uniforms = 1);

  // What a pipeline draws into, and how.
  struct PipelineKind {
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1;
    Blend blend = Blend::COVER;
    bool wireframe = false;
    // Whether what it draws into has a depth picture too.
    bool hasDepth = true;
    // For a flat picture: whether nothing of what was there counts any more,
    // however see-through it is.
    bool replaces = false;
    // For a mesh: only how far it is from a light, seen from there and from
    // both sides, with nothing of its color.
    bool isForShadows = false;
  };

  // For meshes.
  GpuPipeline MakeMeshPipeline(SDL_GPUDevice* device, const GpuShader& vertex,
                               const GpuShader& fragment,
                               const PipelineKind& kind);
  // For flat pictures, whose corners the vertex shader makes itself. They
  // neither look at what is near or far nor hide anything.
  GpuPipeline MakeFlatPipeline(SDL_GPUDevice* device, const GpuShader& vertex,
                               const GpuShader& fragment,
                               const PipelineKind& kind);

  GpuTexture MakeTexture(SDL_GPUDevice* device, SDL_GPUTextureFormat format,
                         SDL_GPUTextureUsageFlags usage, std::uint32_t width,
                         std::uint32_t height, std::uint32_t sizes = 1,
                         SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1);

  // Sets what a pass draws with, and only when it is something else than
  // before: that is most of what a mesh costs the processor.
  class PassState {
  public:
    explicit PassState(SDL_GPURenderPass* pass);

    [[nodiscard]] SDL_GPURenderPass* Pass() const;
    void Use(SDL_GPUGraphicsPipeline* next);
    // The texture the fragment shader reads.
    void Read(SDL_GPUTexture* next, SDL_GPUSampler* nextSampler);

  private:
    SDL_GPURenderPass* pass;
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
    SDL_GPUTexture* texture = nullptr;
    SDL_GPUSampler* sampler = nullptr;
  };

  // What a layer should be like.
  struct LayerKind {
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUTextureUsageFlags usage = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1;
  };

  // Makes the layer anew if it isn't of this size and these samples.
  void Fit(SDL_GPUDevice* device, Layer& layer, const LayerKind& kind);

}  // namespace ace::render
