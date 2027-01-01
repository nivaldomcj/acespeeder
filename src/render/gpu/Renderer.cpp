#include "render/gpu/Renderer.hpp"

#include "render/gpu/Glow.hpp"
#include "render/gpu/GpuParts.hpp"
#include "render/gpu/ShadowMap.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <string_view>
#include <utility>
#include <vector>

namespace ace::render {

  namespace {

    // clang-format off
#include "render/shaders/Shaders.inc"
    // clang-format on

    // The vertex shaders that more than one pipeline has.
    const ShaderCode LIT_VERTEX{
        .metal = SCENE_VERT_MSL,
        .vulkan = SCENE_VERT_SPIRV,
        .direct3d = SCENE_VERT_DXIL,
    };
    const ShaderCode MIRROR_VERTEX{
        .metal = MIRROR_VERT_MSL,
        .vulkan = MIRROR_VERT_SPIRV,
        .direct3d = MIRROR_VERT_DXIL,
    };
    const ShaderCode PLAIN_VERTEX{
        .metal = PLAIN_VERT_MSL,
        .vulkan = PLAIN_VERT_SPIRV,
        .direct3d = PLAIN_VERT_DXIL,
    };

    // The most first.
    struct SampleCount {
      int number = 1;
      SDL_GPUSampleCount count = SDL_GPU_SAMPLECOUNT_1;
    };
    constexpr std::array<SampleCount, 3> SAMPLE_COUNTS{
        {
            {.number = 4, .count = SDL_GPU_SAMPLECOUNT_4},
            {.number = 2, .count = SDL_GPU_SAMPLECOUNT_2},
            {.number = 1, .count = SDL_GPU_SAMPLECOUNT_1},
        },
    };
    constexpr SDL_GPUTextureFormat PICTURE_FORMAT =
        SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

    // More halves than any texture has.
    constexpr float SMALLEST_SIZE = 32.0f;

    // Twice as much, the most there is, looks no better on the courses.
    constexpr float MOST_ANISOTROPY = 8.0f;

    // What Scene.frag.hlsl calls Look.
    struct LookUniforms {
      Float4 fogColor;
      Float4 fogAndShading;
      Float4 lightPlace;
      Float4 lightColor;
      // Only what mirrors reads these.
      Float4 mirror;
      Float4 towardsLight;
      Float4 shine;
      // Only what shadows fall on reads this.
      Float4 within;
      Float4 farthest;
    };

    // The scene's point light, if there is one that falls on the item.
    const PointLight* LightOn(const SceneItem& item, const Scene& scene) {
      if (!scene.pointLight || !item.look.catchesLight) {
        return nullptr;
      }
      const PointLight& light = *scene.pointLight;
      const Ball ball = BallAround(item);
      const float away = Length(light.position - ball.middle);
      return away < ball.radius + light.reach ? &light : nullptr;
    }

    bool Mirrors(const Look& look, const Scene& scene) {
      return scene.surroundings != nullptr && look.mirror &&
             look.shading != Shading::UNLIT && look.blend == Blend::COVER &&
             !look.wireframe;
    }

    // A race without the glow is better than none.
    std::unique_ptr<Glow> MakeGlow(const Gpu& gpu) {
      try {
        return std::make_unique<Glow>(gpu);
      } catch (const RenderError& error) {
        SDL_Log("%s: no glow", error.what());
        return nullptr;
      }
    }

    // A list of commands for the graphics processor. It is sent even when
    // something fails before it is complete.
    class Commands {
    public:
      explicit Commands(SDL_GPUDevice* device)
          : device(device),
            buffer(Checked(SDL_AcquireGPUCommandBuffer(device),
                           "SDL_AcquireGPUCommandBuffer")) {}
      ~Commands() {
        if (buffer != nullptr) {
          SDL_SubmitGPUCommandBuffer(buffer);
        }
      }
      Commands(const Commands&) = delete;
      Commands& operator=(const Commands&) = delete;
      Commands(Commands&&) = delete;
      Commands& operator=(Commands&&) = delete;

      [[nodiscard]] SDL_GPUCommandBuffer* Get() const {
        return buffer;
      }

      void Submit() {
        Check(SDL_SubmitGPUCommandBuffer(std::exchange(buffer, nullptr)),
              "SDL_SubmitGPUCommandBuffer");
      }

      // Also waits until the graphics processor is done.
      void Finish() {
        const GpuFence fence =
            Checked(GpuFence(SDL_SubmitGPUCommandBufferAndAcquireFence(
                                 std::exchange(buffer, nullptr)),
                             {device}),
                    "SDL_SubmitGPUCommandBufferAndAcquireFence");
        SDL_GPUFence* const waitFor = fence.get();
        Check(SDL_WaitForGPUFences(device, true, &waitFor, 1),
              "SDL_WaitForGPUFences");
      }

    private:
      SDL_GPUDevice* device;
      SDL_GPUCommandBuffer* buffer;
    };

    // Memory both processors can reach, to bring data over.
    GpuTransferBuffer MakeTransferBuffer(SDL_GPUDevice* device,
                                         std::size_t size,
                                         SDL_GPUTransferBufferUsage usage) {
      const SDL_GPUTransferBufferCreateInfo info{
          .usage = usage,
          .size = static_cast<std::uint32_t>(size),
      };
      return Checked(GpuTransferBuffer(
                         SDL_CreateGPUTransferBuffer(device, &info), {device}),
                     "SDL_CreateGPUTransferBuffer");
    }

    GpuTransferBuffer Upload(SDL_GPUDevice* device,
                             std::span<const std::byte> data) {
      GpuTransferBuffer buffer = MakeTransferBuffer(
          device, data.size(), SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD);
      void* const memory =
          Checked(SDL_MapGPUTransferBuffer(device, buffer.get(), false),
                  "SDL_MapGPUTransferBuffer");
      std::memcpy(memory, data.data(), data.size());
      SDL_UnmapGPUTransferBuffer(device, buffer.get());
      return buffer;
    }

    // Copies something over right away.
    void Copy(SDL_GPUDevice* device, const auto& record) {
      Commands commands(device);
      SDL_GPUCopyPass* const pass = SDL_BeginGPUCopyPass(commands.Get());
      record(pass);
      SDL_EndGPUCopyPass(pass);
      commands.Submit();
    }

    assets::Picture WhitePixel() {
      return {.width = 1, .height = 1, .pixels = {255, 255, 255, 255}};
    }

    // What the shader writes into the picture's fourth number for the smear: 1
    // how near it is, 0 that it stays sharp, -1 that it does where it shines.
    float RushOf(const Look& look) {
      if (look.rushesPast) {
        return 1.0f;
      }
      return look.blend == Blend::ADD ? -1.0f : 0.0f;
    }

    // The doors before and after a race have edges to be smoothed: nothing is
    // smeared behind them.
    bool IsSmeared(const Scene& scene) {
      return scene.rush && scene.front.empty();
    }

  }  // namespace

  Mesh::Mesh(const Gpu& gpu, std::span<const Vertex> corners)
      : cornerCount(static_cast<std::uint32_t>(corners.size())) {
    auto& [low, high] = bounds;
    low = high = corners.front().position;
    for (const Vertex& corner : corners) {
      const auto& [x, y, z] = corner.position;
      low = {
          .x = std::min(low.x, x),
          .y = std::min(low.y, y),
          .z = std::min(low.z, z),
      };
      high = {
          .x = std::max(high.x, x),
          .y = std::max(high.y, y),
          .z = std::max(high.z, z),
      };
    }
    around = {
        .middle = 0.5f * (low + high),
        .radius = 0.5f * Length(high - low),
    };
    SDL_GPUDevice* const device = gpu.Device();
    const auto bytes = std::as_bytes(corners);
    const SDL_GPUBufferCreateInfo info{
        .usage = SDL_GPU_BUFFERUSAGE_VERTEX,
        .size = static_cast<std::uint32_t>(bytes.size()),
    };
    buffer = Checked(GpuBuffer(SDL_CreateGPUBuffer(device, &info), {device}),
                     "SDL_CreateGPUBuffer");
    const GpuTransferBuffer upload = Upload(device, bytes);
    Copy(device, [&](SDL_GPUCopyPass* pass) {
      const SDL_GPUTransferBufferLocation from{
          .transfer_buffer = upload.get(),
      };
      const SDL_GPUBufferRegion to{.buffer = buffer.get(), .size = info.size};
      SDL_UploadToGPUBuffer(pass, &from, &to, false);
    });
  }

  const Ball& Mesh::Around() const {
    return around;
  }

  const Box& Mesh::Bounds() const {
    return bounds;
  }

  std::uint32_t Mesh::CornerCount() const {
    return cornerCount;
  }

  namespace {

    // The longest side a texture can have: what every graphics processor of a
    // computer or an Apple device takes, and every one of an Android phone.
#ifdef SDL_PLATFORM_ANDROID
    constexpr std::size_t LONGEST_SIDE = 8192;
#else
    constexpr std::size_t LONGEST_SIDE = 16'384;
#endif

  }  // namespace

  Texture::Texture(const Gpu& gpu, const assets::Picture& picture, Sizes sizes)
      : width(static_cast<float>(picture.width)),
        height(static_cast<float>(picture.height)) {
    SDL_GPUDevice* const device = gpu.Device();
    // The largest first, then each one's half.
    std::vector<assets::Picture> pictures{
        assets::FittingWithin(picture, LONGEST_SIDE),
    };
    // Eight pixels for each of the four pictures along a side of a sheet.
    const std::size_t smallest = sizes == Sizes::OF_SHEET ? 32 : 1;
    while (sizes != Sizes::ONE &&
           std::min(pictures.back().width, pictures.back().height) > smallest) {
      pictures.push_back(assets::HalfSize(pictures.back()));
    }
    texture = MakeTexture(device, PICTURE_FORMAT, SDL_GPU_TEXTUREUSAGE_SAMPLER,
                          static_cast<std::uint32_t>(pictures.front().width),
                          static_cast<std::uint32_t>(pictures.front().height),
                          static_cast<std::uint32_t>(pictures.size()));
    std::vector<GpuTransferBuffer> uploads;
    uploads.reserve(pictures.size());
    for (const assets::Picture& size : pictures) {
      uploads.push_back(Upload(device, std::as_bytes(std::span(size.pixels))));
    }
    Copy(device, [&](SDL_GPUCopyPass* pass) {
      for (std::size_t i = 0; i < pictures.size(); ++i) {
        const SDL_GPUTextureTransferInfo from{
            .transfer_buffer = uploads.at(i).get(),
        };
        const SDL_GPUTextureRegion to{
            .texture = texture.get(),
            .mip_level = static_cast<std::uint32_t>(i),
            .w = static_cast<std::uint32_t>(pictures.at(i).width),
            .h = static_cast<std::uint32_t>(pictures.at(i).height),
            .d = 1,
        };
        SDL_UploadToGPUTexture(pass, &from, &to, false);
      }
    });
  }

  float Texture::Width() const {
    return width;
  }

  float Texture::Height() const {
    return height;
  }

  namespace {

    // How many units wide a picture of this shape is.
    float UnitsAcross(float aspect) {
      return SCREEN_HEIGHT * aspect;
    }

  }  // namespace

  Area AreaOf(std::optional<float> aspect, std::uint32_t width,
              std::uint32_t height) {
    Area area{.width = width, .height = height};
    if (!aspect) {
      return area;
    }
    const auto wide = static_cast<float>(width);
    const auto high = static_cast<float>(height);
    // Never less than a pixel, however thin the window is.
    const auto whole = [](float length) {
      return std::max(static_cast<std::uint32_t>(std::lround(length)), 1U);
    };
    if (wide > high * *aspect) {
      area.width = std::min(whole(high * *aspect), width);
    } else {
      area.height = std::min(whole(wide / *aspect), height);
    }
    area.left = (width - area.width) / 2;
    area.top = (height - area.height) / 2;
    return area;
  }

  PixelScale PixelScaleOf(const Area& area, float aspect) {
    return {
        .across = static_cast<float>(area.width) / UnitsAcross(aspect),
        .down = static_cast<float>(area.height) / SCREEN_HEIGHT,
    };
  }

  int NearestSamples(int wanted, const std::function<bool(int)>& canDo) {
    if (wanted > 1) {
      for (const int samples : {wanted, 4, 2}) {
        if (canDo(samples)) {
          return samples;
        }
      }
    }
    return 1;
  }

  Renderer::Renderer(const Gpu& gpu, SDL_GPUTextureFormat colorFormat,
                     const Smoothing& smoothing)
      : gpu(&gpu),
        device(gpu.Device()),
        colorFormat(colorFormat),
        smoothing(smoothing),
        samples(SamplesFor(smoothing.samples)),
        glow(MakeGlow(gpu)),
        pipelines(MakePipelines()),
        white(gpu, WhitePixel()) {
    // As the original asks of Direct3D: smooth, and no smaller copies of a
    // texture for far away. Textures repeat past their edges.
    SDL_GPUSamplerCreateInfo samplerInfo{
        .min_filter = SDL_GPU_FILTER_LINEAR,
        .mag_filter = SDL_GPU_FILTER_LINEAR,
        .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
        .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
        .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
        .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
    };
    const auto makeSampler = [&] {
      return Checked(
          GpuSampler(SDL_CreateGPUSampler(device, &samplerInfo), {device}),
          "SDL_CreateGPUSampler");
    };
    plainSampler = makeSampler();
    // Blends from one size to the next.
    samplerInfo.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    samplerInfo.max_lod = SMALLEST_SIZE;
    // At a flat angle a pixel shows a long and narrow piece of the texture:
    // several places along it are read, instead of a size as small as the
    // piece is long.
    samplerInfo.enable_anisotropy = gpu.HasAnisotropy();
    samplerInfo.max_anisotropy = MOST_ANISOTROPY;
    smoothSampler = makeSampler();
  }

  Renderer::~Renderer() = default;

  SDL_GPUSampleCount Renderer::SamplesFor(int wanted) const {
    const auto countOf = [](int number) {
      const auto* const found =
          std::ranges::find(SAMPLE_COUNTS, number, &SampleCount::number);
      return found == SAMPLE_COUNTS.end() ? SDL_GPU_SAMPLECOUNT_1
                                          : found->count;
    };
    return countOf(NearestSamples(wanted, [&](int number) {
      const SDL_GPUSampleCount count = countOf(number);
      return SDL_GPUTextureSupportsSampleCount(device, colorFormat, count) &&
             SDL_GPUTextureSupportsSampleCount(device, DEPTH_FORMAT, count);
    }));
  }

  void Renderer::Set(const Smoothing& next) {
    const bool isOther = next.samples != smoothing.samples;
    smoothing = next;
    if (isOther) {
      Take(SamplesFor(next.samples));
    }
  }

  void Renderer::Take(SDL_GPUSampleCount next) {
    if (samples == next) {
      return;
    }
    const SDL_GPUSampleCount last = std::exchange(samples, next);
    try {
      pipelines = MakePipelines();
    } catch (const RenderError&) {
      samples = last;
      throw;
    }
    // Made anew for the next shadows.
    shadowed = {};
    sampled = {};
  }

  int Renderer::Samples() const {
    const auto* const found =
        std::ranges::find(SAMPLE_COUNTS, samples, &SampleCount::count);
    return found == SAMPLE_COUNTS.end() ? 1 : found->number;
  }

  GpuPipeline Renderer::MakePipeline(const ShaderCode& vertex,
                                     const ShaderCode& fragment, Blend blend,
                                     bool wireframe, std::uint32_t textures,
                                     std::uint32_t uniforms) const {
    return MakeMeshPipeline(
        device, MakeShader(device, vertex, SDL_GPU_SHADERSTAGE_VERTEX, 0, 2),
        MakeShader(device, fragment, SDL_GPU_SHADERSTAGE_FRAGMENT, textures,
                   uniforms),
        {
            .format = colorFormat,
            .samples = samples,
            .blend = blend,
            .wireframe = wireframe,
        });
  }

  Renderer::Pipelines Renderer::MakePipelines() const {
    Pipelines made;
    const ShaderCode fragment{
        .metal = SCENE_FRAG_MSL,
        .vulkan = SCENE_FRAG_SPIRV,
        .direct3d = SCENE_FRAG_DXIL,
    };
    made.covering = MakePipeline(LIT_VERTEX, fragment, Blend::COVER);
    made.adding = MakePipeline(LIT_VERTEX, fragment, Blend::ADD);
    made.mirroring = MakePipeline(MIRROR_VERTEX,
                                  {
                                      .metal = MIRROR_FRAG_MSL,
                                      .vulkan = MIRROR_FRAG_SPIRV,
                                      .direct3d = MIRROR_FRAG_DXIL,
                                  },
                                  Blend::COVER, false, 2);
    const ShaderCode plainFragment{
        .metal = PLAIN_FRAG_MSL,
        .vulkan = PLAIN_FRAG_SPIRV,
        .direct3d = PLAIN_FRAG_DXIL,
    };
    made.plainCovering =
        MakePipeline(PLAIN_VERTEX, plainFragment, Blend::COVER);
    made.plainAdding = MakePipeline(PLAIN_VERTEX, plainFragment, Blend::ADD);
    made.plainShading = MakePipeline(PLAIN_VERTEX, plainFragment, Blend::SHADE);
#ifdef SDL_PLATFORM_ANDROID
    // Many phones can't draw lines in place of surfaces, and SDL would fill
    // them without a word. These shaders leave out what is inside.
    made.wires = MakePipeline(
        {
            .metal = WIRES_VERT_MSL,
            .vulkan = WIRES_VERT_SPIRV,
            .direct3d = WIRES_VERT_DXIL,
        },
        {
            .metal = WIRES_FRAG_MSL,
            .vulkan = WIRES_FRAG_SPIRV,
            .direct3d = WIRES_FRAG_DXIL,
        },
        Blend::COVER);
#else
    made.wires = MakePipeline(LIT_VERTEX, fragment, Blend::COVER, true);
#endif
    const GpuShader flatVertex = MakeShader(device,
                                            {
                                                .metal = FLAT_VERT_MSL,
                                                .vulkan = FLAT_VERT_SPIRV,
                                                .direct3d = FLAT_VERT_DXIL,
                                            },
                                            SDL_GPU_SHADERSTAGE_VERTEX, 0);
    const GpuShader flatFragment = MakeShader(device,
                                              {
                                                  .metal = FLAT_FRAG_MSL,
                                                  .vulkan = FLAT_FRAG_SPIRV,
                                                  .direct3d = FLAT_FRAG_DXIL,
                                              },
                                              SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
    const auto flatPipeline = [&](Blend blend) {
      return MakeFlatPipeline(
          device, flatVertex, flatFragment,
          {.format = colorFormat, .samples = samples, .blend = blend});
    };
    made.flatCovering = flatPipeline(Blend::COVER);
    made.flatAdding = flatPipeline(Blend::ADD);
    return made;
  }

  Renderer::ShadowedPipelines Renderer::MakeShadowedPipelines() const {
    // Each reads the light's pictures too, and where they lie.
    return {
        .lit = MakePipeline(LIT_VERTEX,
                            {
                                .metal = SHADOWED_FRAG_MSL,
                                .vulkan = SHADOWED_FRAG_SPIRV,
                                .direct3d = SHADOWED_FRAG_DXIL,
                            },
                            Blend::COVER, false, 2, 2),
        .mirroring = MakePipeline(MIRROR_VERTEX,
                                  {
                                      .metal = SHADOWEDMIRROR_FRAG_MSL,
                                      .vulkan = SHADOWEDMIRROR_FRAG_SPIRV,
                                      .direct3d = SHADOWEDMIRROR_FRAG_DXIL,
                                  },
                                  Blend::COVER, false, 3, 2),
        .plain = MakePipeline(PLAIN_VERTEX,
                              {
                                  .metal = SHADOWEDPLAIN_FRAG_MSL,
                                  .vulkan = SHADOWEDPLAIN_FRAG_SPIRV,
                                  .direct3d = SHADOWEDPLAIN_FRAG_DXIL,
                              },
                              Blend::COVER, false, 2, 2),
    };
  }

  bool Renderer::ReadyShadows() {
    if (isWithoutShadows) {
      return false;
    }
    // A race without them is better than none.
    try {
      if (!shadows) {
        shadows = std::make_unique<ShadowMap>(*gpu);
      }
      if (!shadowed.plain) {
        shadowed = MakeShadowedPipelines();
      }
    } catch (const RenderError& error) {
      SDL_Log("%s: no shadows thrown", error.what());
      shadows.reset();
      shadowed = {};
      isWithoutShadows = true;
    }
    return !isWithoutShadows;
  }

  void Renderer::FitLayers(std::uint32_t width, std::uint32_t height) {
    try {
      Fit(device, depth,
          {
              .format = DEPTH_FORMAT,
              .usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET,
              .width = width,
              .height = height,
              .samples = samples,
          });
      if (samples != SDL_GPU_SAMPLECOUNT_1) {
        Fit(device, sampled,
            {
                .format = colorFormat,
                .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
                .width = width,
                .height = height,
                .samples = samples,
            });
      }
    } catch (const RenderError& error) {
      if (samples == SDL_GPU_SAMPLECOUNT_1) {
        throw;
      }
      // Too large for its memory: better with steps than no picture.
      SDL_Log("%s: no smooth edges", error.what());
      Take(SDL_GPU_SAMPLECOUNT_1);
      FitLayers(width, height);
    }
  }

  void Renderer::Draw(const Scene& scene, SDL_GPUCommandBuffer* commands,
                      SDL_GPUTexture* target, std::uint32_t width,
                      std::uint32_t height) {
    FitLayers(width, height);
    const bool isSampled = samples != SDL_GPU_SAMPLECOUNT_1;
    const Area area = AreaOf(scene.aspect, width, height);
    const bool isWhole = area == Area{.width = width, .height = height};
    const Color around = isWhole ? scene.background : Color{};
    SDL_GPUSampler* const sampler =
        smoothing.isSmoothFarAway ? smoothSampler.get() : plainSampler.get();
    const bool hasGlow =
        glow && glow->Prepare(scene, area,
                              {.white = &white, .sampler = sampler}, commands);
    if (scene.shadows && ReadyShadows()) {
      shadows->Prepare(scene, commands);
    } else if (shadows) {
      shadows->Rest();
    }
    const bool isRushing = IsSmeared(scene) && FitRush(width, height);
    SDL_GPUTexture* const first = isRushing ? unsmeared.texture.get() : target;
    const SDL_GPUColorTargetInfo colorTarget{
        .texture = isSampled ? sampled.texture.get() : first,
        .clear_color =
            {
                .r = around.red,
                .g = around.green,
                .b = around.blue,
                .a = 1.0f,
            },
        .load_op = SDL_GPU_LOADOP_CLEAR,
        // Averages the samples into the target.
        .store_op = isSampled ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE,
        .resolve_texture = isSampled ? first : nullptr,
    };
    const SDL_GPUDepthStencilTargetInfo depthTarget{
        .texture = depth.texture.get(),
        .clear_depth = 0.0f,
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_DONT_CARE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
    };
    SDL_GPURenderPass* pass =
        SDL_BeginGPURenderPass(commands, &colorTarget, 1, &depthTarget);
    PassState state(pass);
    const SDL_GPUViewport viewport{
        .x = static_cast<float>(area.left),
        .y = static_cast<float>(area.top),
        .w = static_cast<float>(area.width),
        .h = static_cast<float>(area.height),
        .max_depth = 1.0f,
    };
    const SDL_Rect inside{
        .x = static_cast<int>(area.left),
        .y = static_cast<int>(area.top),
        .w = static_cast<int>(area.width),
        .h = static_cast<int>(area.height),
    };
    SDL_SetGPUViewport(pass, &viewport);
    SDL_SetGPUScissor(pass, &inside);
    const float across = UnitsAcross(scene.aspect.value_or(SCREEN_ASPECT));
    if (!isWhole) {
      DrawFlat(
          {
              .to = {.right = across, .bottom = SCREEN_HEIGHT},
              .tint = scene.background,
          },
          across, SCREEN_HEIGHT, commands, state);
    }
    const float aspect = viewport.w / viewport.h;
    const ViewUniforms view = ViewUniformsOf(scene, aspect, scene.light);
    SDL_PushGPUVertexUniformData(commands, VIEW_SLOT, &view, sizeof view);
    for (const SceneItem& item : scene.items) {
      if (IsInSight(BallAround(item), scene.camera, aspect)) {
        DrawItem(item, scene, commands, state, isRushing);
      }
    }
    if (hasGlow) {
      glow->AddTo(state, commands, pipelines.flatAdding.get());
    }
    if (isRushing) {
      // What follows stays sharp: it goes over the smeared picture. Nothing
      // of that has edges to smooth, which would cost as much again.
      SDL_EndGPURenderPass(pass);
      const SDL_GPUColorTargetInfo smearedTarget{
          .texture = target,
          .clear_color = colorTarget.clear_color,
          .load_op = isWhole ? SDL_GPU_LOADOP_DONT_CARE : SDL_GPU_LOADOP_CLEAR,
          .store_op = SDL_GPU_STOREOP_STORE,
      };
      pass = SDL_BeginGPURenderPass(commands, &smearedTarget, 1, nullptr);
      state = PassState(pass);
      SDL_SetGPUViewport(pass, &viewport);
      SDL_SetGPUScissor(pass, &inside);
      Smear(scene, area, commands, state);
    }
    const auto drawFlats = [&] {
      for (const FlatItem& item : scene.flats) {
        DrawFlat(item, across, SCREEN_HEIGHT, commands, state, isRushing);
      }
    };
    if (!scene.areFlatsOverFront) {
      drawFlats();
    }
    DrawFront(scene, aspect, commands, state);
    if (scene.areFlatsOverFront) {
      drawFlats();
    }
    DrawTop(scene, width, height, commands, state, isRushing);
    SDL_EndGPURenderPass(pass);
  }

  void Renderer::DrawFront(const Scene& scene, float aspect,
                           SDL_GPUCommandBuffer* commands, PassState& state) {
    if (scene.frontLight && !scene.front.empty()) {
      const ViewUniforms front =
          ViewUniformsOf(scene, aspect, *scene.frontLight);
      SDL_PushGPUVertexUniformData(commands, VIEW_SLOT, &front, sizeof front);
    }
    for (const SceneItem& item : scene.front) {
      DrawItem(item, scene, commands, state);
    }
  }

  void Renderer::DrawTop(const Scene& scene, std::uint32_t width,
                         std::uint32_t height, SDL_GPUCommandBuffer* commands,
                         PassState& state, bool isOver) {
    if (scene.top.empty()) {
      return;
    }
    const SDL_GPUViewport everything{
        .w = static_cast<float>(width),
        .h = static_cast<float>(height),
        .max_depth = 1.0f,
    };
    const SDL_Rect whole{
        .w = static_cast<int>(width),
        .h = static_cast<int>(height),
    };
    SDL_SetGPUViewport(state.Pass(), &everything);
    SDL_SetGPUScissor(state.Pass(), &whole);
    for (const FlatItem& item : scene.top) {
      DrawFlat(item, everything.w, everything.h, commands, state, isOver);
    }
  }

  SDL_GPUGraphicsPipeline* Renderer::PipelineFor(const Look& look,
                                                 bool isMirror,
                                                 bool isShadowed) const {
    if (look.wireframe) {
      return pipelines.wires.get();
    }
    if (isMirror) {
      return isShadowed ? shadowed.mirroring.get() : pipelines.mirroring.get();
    }
    if (isShadowed) {
      return look.shading == Shading::UNLIT ? shadowed.plain.get()
                                            : shadowed.lit.get();
    }
    if (look.blend == Blend::SHADE) {
      return pipelines.plainShading.get();
    }
    const bool isAdded = look.blend == Blend::ADD;
    if (look.shading == Shading::UNLIT) {
      return isAdded ? pipelines.plainAdding.get()
                     : pipelines.plainCovering.get();
    }
    return isAdded ? pipelines.adding.get() : pipelines.covering.get();
  }

  bool Renderer::FitRush(std::uint32_t width, std::uint32_t height) {
    if (!ReadyRush()) {
      return false;
    }
    try {
      Fit(device, unsmeared,
          {
              .format = colorFormat,
              .usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET |
                       SDL_GPU_TEXTUREUSAGE_SAMPLER,
              .width = width,
              .height = height,
          });
    } catch (const RenderError& error) {
      SDL_Log("%s: nothing is smeared", error.what());
      isWithoutRush = true;
    }
    return !isWithoutRush;
  }

  bool Renderer::ReadyRush() {
    if (isWithoutRush) {
      return false;
    }
    // A race without it is better than none.
    try {
      if (!smearing) {
        const GpuShader vertex = MakeShader(device,
                                            {
                                                .metal = FLAT_VERT_MSL,
                                                .vulkan = FLAT_VERT_SPIRV,
                                                .direct3d = FLAT_VERT_DXIL,
                                            },
                                            SDL_GPU_SHADERSTAGE_VERTEX, 0);
        const GpuShader fragment = MakeShader(device,
                                              {
                                                  .metal = RUSH_FRAG_MSL,
                                                  .vulkan = RUSH_FRAG_SPIRV,
                                                  .direct3d = RUSH_FRAG_DXIL,
                                              },
                                              SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
        smearing = MakeFlatPipeline(
            device, vertex, fragment,
            {.format = colorFormat, .hasDepth = false, .replaces = true});
        const GpuShader flat = MakeShader(device,
                                          {
                                              .metal = FLAT_FRAG_MSL,
                                              .vulkan = FLAT_FRAG_SPIRV,
                                              .direct3d = FLAT_FRAG_DXIL,
                                          },
                                          SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
        flatCoveringOver = MakeFlatPipeline(
            device, vertex, flat, {.format = colorFormat, .hasDepth = false});
        flatAddingOver = MakeFlatPipeline(
            device, vertex, flat,
            {.format = colorFormat, .blend = Blend::ADD, .hasDepth = false});
        const SDL_GPUSamplerCreateInfo info{
            .min_filter = SDL_GPU_FILTER_LINEAR,
            .mag_filter = SDL_GPU_FILTER_LINEAR,
            .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
            .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
            .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
            .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        };
        edgeSampler =
            Checked(GpuSampler(SDL_CreateGPUSampler(device, &info), {device}),
                    "SDL_CreateGPUSampler");
      }
    } catch (const RenderError& error) {
      SDL_Log("%s: nothing is smeared", error.what());
      isWithoutRush = true;
    }
    return !isWithoutRush;
  }

  void Renderer::Smear(const Scene& scene, const Area& area,
                       SDL_GPUCommandBuffer* commands, PassState& state) {
    // The one of Scene.frag.hlsl, and the longest smear in picture heights.
    constexpr float NEAR = 40.0f;
    constexpr float LONGEST = 0.12f;
    struct SmearUniforms {
      Float4 way;
      Float4 view;
      Float4 part;
    };
    const Camera& camera = scene.camera;
    const math::Vector3 way =
        ToLocal(scene.rush.value_or(math::Vector3{}), camera.orientation);
    const auto across = static_cast<float>(unsmeared.width);
    const auto down = static_cast<float>(unsmeared.height);
    const auto width = static_cast<float>(area.width);
    const auto height = static_cast<float>(area.height);
    const Float4 part{
        static_cast<float>(area.left) / across,
        static_cast<float>(area.top) / down,
        static_cast<float>(area.left + area.width) / across,
        static_cast<float>(area.top + area.height) / down,
    };
    const SmearUniforms look{
        .way = {way.x / NEAR, way.y / NEAR, way.z / NEAR, LONGEST},
        .view =
            {
                camera.halfHeight * width / height,
                camera.halfHeight,
                width,
                height,
            },
        .part = part,
    };
    const FlatPlaceUniforms place{
        .to = {-1.0f, 1.0f, 1.0f, -1.0f},
        .from = part,
        .lean = {},
    };
    state.Use(smearing.get());
    state.Read(unsmeared.texture.get(), edgeSampler.get());
    SDL_PushGPUVertexUniformData(commands, 0, &place, sizeof place);
    SDL_PushGPUFragmentUniformData(commands, 0, &look, sizeof look);
    SDL_DrawGPUPrimitives(state.Pass(), 6, 1, 0, 0);
  }

  void Renderer::DrawItem(const SceneItem& item, const Scene& scene,
                          SDL_GPUCommandBuffer* commands, PassState& state,
                          bool isRushing) {
    const Look& look = item.look;
    const ObjectUniforms object = ObjectUniformsOf(item);
    // Fog hides a light or a shade by taking it away, not by shining itself.
    const Color fogColor =
        look.blend == Blend::COVER ? look.fog.value_or(Fog{}).color : Color{};
    const float rushes = isRushing ? RushOf(look) : 0.0f;
    LookUniforms lookUniforms{
        .fogColor =
            {
                fogColor.red,
                fogColor.green,
                fogColor.blue,
                rushes,
            },
        .fogAndShading = FogUniformsOf(look),
    };
    if (const PointLight* const light = LightOn(item, scene)) {
      const auto& [position, color, reach] = *light;
      lookUniforms.lightPlace =
          With(position - scene.camera.position, 1.0f / (reach * reach));
      lookUniforms.lightColor = With(color);
    }
    const std::optional<ShadowMap::Place> shadowPlace =
        shadows ? shadows->PlaceOn(item) : std::nullopt;
    const bool isShadowed = shadowPlace.has_value();
    if (shadowPlace) {
      lookUniforms.lightColor.at(3) = look.shadowed;
      lookUniforms.within = shadowPlace->within;
      lookUniforms.farthest = {shadowPlace->farthest};
    }
    const bool isMirror = Mirrors(look, scene);
    if (isMirror) {
      const Color& light = scene.light.color;
      const Color& specular = look.gloss.specular;
      const Mirror mirror = look.mirror.value_or(Mirror{});
      lookUniforms.mirror = {mirror.before, mirror.along};
      lookUniforms.towardsLight =
          With(-1.0f * scene.light.direction, mirror.power);
      lookUniforms.shine = {
          specular.red * light.red,
          specular.green * light.green,
          specular.blue * light.blue,
      };
    }
    SDL_PushGPUVertexUniformData(commands, 0, &object, sizeof object);
    SDL_PushGPUFragmentUniformData(commands, 0, &lookUniforms,
                                   sizeof lookUniforms);

    state.Use(PipelineFor(look, isMirror, isShadowed));
    const SDL_GPUBufferBinding buffer{.buffer = item.mesh->buffer.get()};
    SDL_BindGPUVertexBuffers(state.Pass(), 0, &buffer, 1);
    const Texture& texture = item.texture == nullptr ? white : *item.texture;
    state.Read(texture.texture.get(), smoothing.isSmoothFarAway
                                          ? smoothSampler.get()
                                          : plainSampler.get());
    if (isMirror) {
      const SDL_GPUTextureSamplerBinding surroundings{
          .texture = scene.surroundings->texture.get(),
          .sampler = smoothSampler.get(),
      };
      SDL_BindGPUFragmentSamplers(state.Pass(), 1, &surroundings, 1);
    }
    if (isShadowed) {
      shadows->Read(state.Pass(), isMirror ? 2 : 1);
    }
    SDL_DrawGPUPrimitives(state.Pass(), item.mesh->cornerCount, 1, 0, 0);
  }

  void Renderer::DrawFlat(const FlatItem& item, float width, float height,
                          SDL_GPUCommandBuffer* commands, PassState& state,
                          bool isOver) {
    const Texture& texture = item.texture == nullptr ? white : *item.texture;
    const Rectangle from =
        item.texture == nullptr
            ? Rectangle{.right = texture.width, .bottom = texture.height}
            : item.from;
    const FlatPlaceUniforms place{
        .to =
            {
                item.to.left / width * 2.0f - 1.0f,
                1.0f - item.to.top / height * 2.0f,
                item.to.right / width * 2.0f - 1.0f,
                1.0f - item.to.bottom / height * 2.0f,
            },
        .from =
            {
                from.left / texture.width,
                from.top / texture.height,
                from.right / texture.width,
                from.bottom / texture.height,
            },
        .lean = {item.lean / width * 2.0f},
    };
    // From the middle of its first pixel to the middle of its last.
    const FlatLookUniforms look{
        .tint = With(item.tint),
        .bounds =
            {
                (from.left + 0.5f) / texture.width,
                (from.top + 0.5f) / texture.height,
                (from.right - 0.5f) / texture.width,
                (from.bottom - 0.5f) / texture.height,
            },
    };
    SDL_PushGPUVertexUniformData(commands, 0, &place, sizeof place);
    SDL_PushGPUFragmentUniformData(commands, 0, &look, sizeof look);
    const bool isAdded = item.blend == Blend::ADD;
    const GpuPipeline& covering =
        isOver ? flatCoveringOver : pipelines.flatCovering;
    const GpuPipeline& adding = isOver ? flatAddingOver : pipelines.flatAdding;
    state.Use(isAdded ? adding.get() : covering.get());
    state.Read(texture.texture.get(), plainSampler.get());
    SDL_DrawGPUPrimitives(state.Pass(), 6, 1, 0, 0);
  }

  bool Renderer::DrawTo(GpuWindow& window, const Scene& scene) {
    WindowPicture picture = window.TakePicture();
    const bool isShown = picture.target != nullptr;
    if (isShown) {
      Draw(scene, picture.commands.get(), picture.target, picture.width,
           picture.height);
    }
    Check(SDL_SubmitGPUCommandBuffer(picture.commands.release()),
          "SDL_SubmitGPUCommandBuffer");
    // Not before drawing: whatever the caller does next, such as taking the
    // keys, is then as new as it can be when it is shown.
    window.WaitForPicture();
    return isShown;
  }

  PictureRenderer::PictureRenderer(const Gpu& gpu)
      : device(gpu.Device()), renderer(gpu, PICTURE_FORMAT) {}

  void PictureRenderer::Set(const Smoothing& next) {
    renderer.Set(next);
  }

  int PictureRenderer::Samples() const {
    return renderer.Samples();
  }

  assets::Picture PictureRenderer::Draw(const Scene& scene, std::uint32_t width,
                                        std::uint32_t height) {
    const GpuTexture target =
        MakeTexture(device, PICTURE_FORMAT, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
                    width, height);
    assets::Picture picture{.width = width, .height = height};
    picture.pixels.resize(picture.width * picture.height *
                          assets::Picture::BYTES_PER_PIXEL);
    const GpuTransferBuffer download = MakeTransferBuffer(
        device, picture.pixels.size(), SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD);

    Commands commands(device);
    renderer.Draw(scene, commands.Get(), target.get(), width, height);
    SDL_GPUCopyPass* const pass = SDL_BeginGPUCopyPass(commands.Get());
    const SDL_GPUTextureRegion from{
        .texture = target.get(),
        .w = width,
        .h = height,
        .d = 1,
    };
    const SDL_GPUTextureTransferInfo to{.transfer_buffer = download.get()};
    SDL_DownloadFromGPUTexture(pass, &from, &to);
    SDL_EndGPUCopyPass(pass);
    commands.Finish();
    const void* const memory =
        Checked(SDL_MapGPUTransferBuffer(device, download.get(), false),
                "SDL_MapGPUTransferBuffer");
    std::memcpy(picture.pixels.data(), memory, picture.pixels.size());
    SDL_UnmapGPUTransferBuffer(device, download.get());
    return picture;
  }

}  // namespace ace::render
