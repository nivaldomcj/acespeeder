#include "render/gpu/Renderer.hpp"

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

    constexpr SDL_GPUTextureFormat DEPTH_FORMAT =
        SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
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

    using Float4 = std::array<float, 4>;
    // By rows; a vector stands to its left.
    using Matrix4 = std::array<Float4, 4>;

    // What Scene.vert.hlsl calls Object.
    struct ObjectUniforms {
      Matrix4 toWorld;
      Matrix4 toClip;
      Float4 viewer;
      Float4 lightDirection;
      Float4 lightColor;
      Float4 ambient;
      Float4 specular;
      Float4 emissive;
      Float4 tint;
      Float4 texturePlace;
      Float4 lit;
    };

    // What Scene.frag.hlsl calls Look.
    struct LookUniforms {
      Float4 fogColor;
      Float4 fogAndShading;
    };

    // What Flat.vert.hlsl calls Place and Flat.frag.hlsl calls Look.
    struct FlatPlaceUniforms {
      Float4 to;
      Float4 from;
      Float4 lean;
    };
    struct FlatLookUniforms {
      Float4 tint;
      Float4 bounds;
    };

    Float4 With(const math::Vector3& vector, float fourth = 0.0f) {
      return {vector.x, vector.y, vector.z, fourth};
    }

    Float4 With(const Color& color, float fourth = 0.0f) {
      return {color.red, color.green, color.blue, fourth};
    }

    Matrix4 ToWorldMatrix(const Placement& placement) {
      const auto& [right, up, forward] = placement.orientation;
      return {
          With(placement.scale.x * right),
          With(placement.scale.y * up),
          With(placement.scale.z * forward),
          With(placement.position, 1.0f),
      };
    }

    // From the world to the screen's own space: x and y from -1 to 1, z
    // from 1 (near) to 0 (far), all still multiplied by the distance. That
    // way around because a float is finest near 0: things far away, of which
    // z hardly differs, stay apart.
    Matrix4 ToClipMatrix(const Camera& camera, float aspect) {
      const auto& [right, up, forward] = camera.orientation;
      const float scaleY = 1.0f / camera.halfHeight;
      const float scaleX = scaleY / aspect;
      const float depth = -camera.near / (camera.far - camera.near);
      const auto row = [&](float x, float y, float z) {
        return Float4{x * scaleX, y * scaleY, z * depth, z};
      };
      const math::Vector3 origin{
          .x = -Dot(camera.position, right),
          .y = -Dot(camera.position, up),
          .z = -Dot(camera.position, forward),
      };
      Float4 last = row(origin.x, origin.y, origin.z);
      last.at(2) -= camera.far * depth;
      return {
          row(right.x, up.x, forward.x),
          row(right.y, up.y, forward.y),
          row(right.z, up.z, forward.z),
          last,
      };
    }

    template <typename Handle>
    Handle Checked(Handle handle, const char* what) {
      if (!handle) {
        throw RenderError(what);
      }
      return handle;
    }

    void Check(bool worked, const char* what) {
      if (!worked) {
        throw RenderError(what);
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

    GpuTexture MakeTexture(SDL_GPUDevice* device, SDL_GPUTextureFormat format,
                           SDL_GPUTextureUsageFlags usage, std::uint32_t width,
                           std::uint32_t height, std::uint32_t sizes = 1,
                           SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1) {
      const SDL_GPUTextureCreateInfo info{
          .type = SDL_GPU_TEXTURETYPE_2D,
          .format = format,
          .usage = usage,
          .width = width,
          .height = height,
          .layer_count_or_depth = 1,
          .num_levels = sizes,
          .sample_count = samples,
      };
      return Checked(GpuTexture(SDL_CreateGPUTexture(device, &info), {device}),
                     "SDL_CreateGPUTexture");
    }

    // A shader as compiled for each graphics system.
    struct ShaderCode {
      std::string_view metal;
      std::span<const std::uint32_t> vulkan;
      std::span<const std::uint32_t> direct3d;
    };

    // The one a device takes.
    struct ShaderVersion {
      SDL_GPUShaderFormat format = SDL_GPU_SHADERFORMAT_INVALID;
      std::span<const std::byte> bytes;
      const char* start = "main";
    };

    ShaderVersion VersionFor(SDL_GPUDevice* device, const ShaderCode& code) {
      const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device);
      if ((formats & SDL_GPU_SHADERFORMAT_MSL) != 0) {
        return {
            .format = SDL_GPU_SHADERFORMAT_MSL,
            .bytes = std::as_bytes(std::span(code.metal)),
            // SPIRV-Cross renames main, which Metal doesn't allow.
            .start = "main0",
        };
      }
      if ((formats & SDL_GPU_SHADERFORMAT_DXIL) != 0) {
        return {
            .format = SDL_GPU_SHADERFORMAT_DXIL,
            .bytes = std::as_bytes(code.direct3d),
        };
      }
      return {
          .format = SDL_GPU_SHADERFORMAT_SPIRV,
          .bytes = std::as_bytes(code.vulkan),
      };
    }

    GpuShader MakeShader(SDL_GPUDevice* device, const ShaderCode& code,
                         SDL_GPUShaderStage stage, std::uint32_t samplers) {
      const ShaderVersion version = VersionFor(device, code);
      const SDL_GPUShaderCreateInfo info{
          .code_size = version.bytes.size(),
          // Plain bytes, as SDL wants them.
          // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
          .code = reinterpret_cast<const std::uint8_t*>(version.bytes.data()),
          .entrypoint = version.start,
          .format = version.format,
          .stage = stage,
          .num_samplers = samplers,
          .num_uniform_buffers = 1,
      };
      return Checked(GpuShader(SDL_CreateGPUShader(device, &info), {device}),
                     "SDL_CreateGPUShader");
    }

    assets::Picture WhitePixel() {
      return {.width = 1, .height = 1, .pixels = {255, 255, 255, 255}};
    }

  }  // namespace

  Mesh::Mesh(const Gpu& gpu, std::span<const Vertex> corners)
      : cornerCount(static_cast<std::uint32_t>(corners.size())) {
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

  Texture::Texture(const Gpu& gpu, const assets::Picture& picture, Sizes sizes)
      : width(static_cast<float>(picture.width)),
        height(static_cast<float>(picture.height)) {
    SDL_GPUDevice* const device = gpu.Device();
    // The largest first, then each one's half.
    std::vector<assets::Picture> pictures{picture};
    // Eight pixels for each of the four pictures along a side of a sheet.
    const std::size_t smallest = sizes == Sizes::OF_SHEET ? 32 : 1;
    while (sizes != Sizes::ONE &&
           std::min(pictures.back().width, pictures.back().height) > smallest) {
      pictures.push_back(assets::HalfSize(pictures.back()));
    }
    texture = MakeTexture(device, PICTURE_FORMAT, SDL_GPU_TEXTUREUSAGE_SAMPLER,
                          static_cast<std::uint32_t>(picture.width),
                          static_cast<std::uint32_t>(picture.height),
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
      : device(gpu.Device()),
        colorFormat(colorFormat),
        smoothing(smoothing),
        samples(SamplesFor(smoothing.samples)),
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
    sampled = {};
  }

  int Renderer::Samples() const {
    const auto* const found =
        std::ranges::find(SAMPLE_COUNTS, samples, &SampleCount::count);
    return found == SAMPLE_COUNTS.end() ? 1 : found->number;
  }

  Renderer::Pipelines Renderer::MakePipelines() const {
    Pipelines made;
    const GpuShader vertexShader = MakeShader(device,
                                              {
                                                  .metal = SCENE_VERT_MSL,
                                                  .vulkan = SCENE_VERT_SPIRV,
                                                  .direct3d = SCENE_VERT_DXIL,
                                              },
                                              SDL_GPU_SHADERSTAGE_VERTEX, 0);
    const GpuShader fragmentShader =
        MakeShader(device,
                   {
                       .metal = SCENE_FRAG_MSL,
                       .vulkan = SCENE_FRAG_SPIRV,
                       .direct3d = SCENE_FRAG_DXIL,
                   },
                   SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
    const auto pipeline = [&](Blend blend, bool wireframe) {
      return MakePipeline(vertexShader.get(), fragmentShader.get(), blend,
                          wireframe);
    };
    made.covering = pipeline(Blend::COVER, false);
    made.adding = pipeline(Blend::ADD, false);
#ifdef SDL_PLATFORM_ANDROID
    // Many phones can't draw lines in place of surfaces, and SDL would fill
    // them without a word. These shaders leave out what is inside.
    made.wires = MakePipeline(MakeShader(device,
                                         {
                                             .metal = WIRES_VERT_MSL,
                                             .vulkan = WIRES_VERT_SPIRV,
                                             .direct3d = WIRES_VERT_DXIL,
                                         },
                                         SDL_GPU_SHADERSTAGE_VERTEX, 0)
                                  .get(),
                              MakeShader(device,
                                         {
                                             .metal = WIRES_FRAG_MSL,
                                             .vulkan = WIRES_FRAG_SPIRV,
                                             .direct3d = WIRES_FRAG_DXIL,
                                         },
                                         SDL_GPU_SHADERSTAGE_FRAGMENT, 1)
                                  .get(),
                              Blend::COVER, false);
#else
    made.wires = pipeline(Blend::COVER, true);
#endif
    made.flatCovering = MakeFlatPipeline(Blend::COVER);
    made.flatAdding = MakeFlatPipeline(Blend::ADD);
    return made;
  }

  GpuPipeline Renderer::MakePipeline(SDL_GPUShader* vertexShader,
                                     SDL_GPUShader* fragmentShader, Blend blend,
                                     bool wireframe) const {
    const SDL_GPUVertexBufferDescription buffer{
        .slot = 0,
        .pitch = sizeof(Vertex),
        .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
    };
    const std::array<SDL_GPUVertexAttribute, 4> attributes{
        {
            {
                .location = 0,
                .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
                .offset = offsetof(Vertex, position),
            },
            {
                .location = 1,
                .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
                .offset = offsetof(Vertex, normal),
            },
            {
                .location = 2,
                .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
                .offset = offsetof(Vertex, u),
            },
            {
                .location = 3,
                .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
                .offset = offsetof(Vertex, color),
            },
        },
    };
    const SDL_GPUColorTargetDescription target{
        .format = colorFormat,
        .blend_state =
            {
                .src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .color_blend_op = SDL_GPU_BLENDOP_ADD,
                .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO,
                .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
                .enable_blend = blend == Blend::ADD,
            },
    };
    const SDL_GPUGraphicsPipelineCreateInfo info{
        .vertex_shader = vertexShader,
        .fragment_shader = fragmentShader,
        .vertex_input_state =
            {
                .vertex_buffer_descriptions = &buffer,
                .num_vertex_buffers = 1,
                .vertex_attributes = attributes.data(),
                .num_vertex_attributes = attributes.size(),
            },
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .rasterizer_state =
            {
                .fill_mode =
                    wireframe ? SDL_GPU_FILLMODE_LINE : SDL_GPU_FILLMODE_FILL,
                .cull_mode = SDL_GPU_CULLMODE_BACK,
                .front_face = SDL_GPU_FRONTFACE_CLOCKWISE,
                // What is nearer than the camera's near is cut off.
                .enable_depth_clip = true,
            },
        .multisample_state = {.sample_count = samples},
        .depth_stencil_state =
            {
                .compare_op = SDL_GPU_COMPAREOP_GREATER_OR_EQUAL,
                .enable_depth_test = true,
                // Light doesn't hide what is drawn behind it later.
                .enable_depth_write = blend == Blend::COVER,
            },
        .target_info =
            {
                .color_target_descriptions = &target,
                .num_color_targets = 1,
                .depth_stencil_format = DEPTH_FORMAT,
                .has_depth_stencil_target = true,
            },
    };
    return Checked(
        GpuPipeline(SDL_CreateGPUGraphicsPipeline(device, &info), {device}),
        "SDL_CreateGPUGraphicsPipeline");
  }

  GpuPipeline Renderer::MakeFlatPipeline(Blend blend) const {
    const GpuShader vertexShader = MakeShader(device,
                                              {
                                                  .metal = FLAT_VERT_MSL,
                                                  .vulkan = FLAT_VERT_SPIRV,
                                                  .direct3d = FLAT_VERT_DXIL,
                                              },
                                              SDL_GPU_SHADERSTAGE_VERTEX, 0);
    const GpuShader fragmentShader =
        MakeShader(device,
                   {
                       .metal = FLAT_FRAG_MSL,
                       .vulkan = FLAT_FRAG_SPIRV,
                       .direct3d = FLAT_FRAG_DXIL,
                   },
                   SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
    const SDL_GPUColorTargetDescription target{
        .format = colorFormat,
        .blend_state =
            {
                .src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .dst_color_blendfactor =
                    blend == Blend::ADD
                        ? SDL_GPU_BLENDFACTOR_ONE
                        : SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                .color_blend_op = SDL_GPU_BLENDOP_ADD,
                .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO,
                .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
                .enable_blend = true,
            },
    };
    // Flat pictures neither look at what is near or far nor hide anything
    // that comes after them.
    const SDL_GPUGraphicsPipelineCreateInfo info{
        .vertex_shader = vertexShader.get(),
        .fragment_shader = fragmentShader.get(),
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        // Nothing lies outside here, and older phones know no other way.
        .rasterizer_state = {.enable_depth_clip = true},
        .multisample_state = {.sample_count = samples},
        .target_info =
            {
                .color_target_descriptions = &target,
                .num_color_targets = 1,
                .depth_stencil_format = DEPTH_FORMAT,
                .has_depth_stencil_target = true,
            },
    };
    return Checked(
        GpuPipeline(SDL_CreateGPUGraphicsPipeline(device, &info), {device}),
        "SDL_CreateGPUGraphicsPipeline");
  }

  void Renderer::Fit(Layer& layer, SDL_GPUTextureFormat format,
                     SDL_GPUTextureUsageFlags usage, std::uint32_t width,
                     std::uint32_t height) const {
    if (layer.texture && layer.width == width && layer.height == height &&
        layer.samples == samples) {
      return;
    }
    // The old one first: two large ones may be too much.
    layer = {};
    layer = {
        .texture =
            MakeTexture(device, format, usage, width, height, 1, samples),
        .width = width,
        .height = height,
        .samples = samples,
    };
  }

  void Renderer::FitLayers(std::uint32_t width, std::uint32_t height) {
    try {
      Fit(depth, DEPTH_FORMAT, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, width,
          height);
      if (samples != SDL_GPU_SAMPLECOUNT_1) {
        Fit(sampled, colorFormat, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, width,
            height);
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
    const SDL_GPUColorTargetInfo colorTarget{
        .texture = isSampled ? sampled.texture.get() : target,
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
        .resolve_texture = isSampled ? target : nullptr,
    };
    const SDL_GPUDepthStencilTargetInfo depthTarget{
        .texture = depth.texture.get(),
        .clear_depth = 0.0f,
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_DONT_CARE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
    };
    SDL_GPURenderPass* const pass =
        SDL_BeginGPURenderPass(commands, &colorTarget, 1, &depthTarget);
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
          across, SCREEN_HEIGHT, commands, pass);
    }
    const float aspect = viewport.w / viewport.h;
    for (const SceneItem& item : scene.items) {
      DrawItem(item, scene, aspect, commands, pass);
    }
    for (const FlatItem& item : scene.flats) {
      DrawFlat(item, across, SCREEN_HEIGHT, commands, pass);
    }
    for (const SceneItem& item : scene.front) {
      DrawItem(item, scene, aspect, commands, pass);
    }
    for (const FlatItem& item : scene.above) {
      DrawFlat(item, across, SCREEN_HEIGHT, commands, pass);
    }
    if (!scene.top.empty()) {
      const SDL_GPUViewport everything{
          .w = static_cast<float>(width),
          .h = static_cast<float>(height),
          .max_depth = 1.0f,
      };
      const SDL_Rect whole{
          .w = static_cast<int>(width),
          .h = static_cast<int>(height),
      };
      SDL_SetGPUViewport(pass, &everything);
      SDL_SetGPUScissor(pass, &whole);
      for (const FlatItem& item : scene.top) {
        DrawFlat(item, everything.w, everything.h, commands, pass);
      }
    }
    SDL_EndGPURenderPass(pass);
  }

  void Renderer::DrawItem(const SceneItem& item, const Scene& scene,
                          float aspect, SDL_GPUCommandBuffer* commands,
                          SDL_GPURenderPass* pass) {
    const Look& look = item.look;
    const ObjectUniforms object{
        .toWorld = ToWorldMatrix(item.placement),
        .toClip = ToClipMatrix(scene.camera, aspect),
        .viewer = With(scene.camera.position),
        .lightDirection = With(scene.light.direction),
        .lightColor = With(scene.light.color),
        .ambient = With(scene.light.ambient),
        .specular = With(look.gloss.specular, look.gloss.power),
        .emissive = With(look.gloss.emissive),
        .tint = With(look.tint),
        .texturePlace = {look.scaleU, look.scaleV, look.moveU, look.moveV},
        .lit = {look.shading == Shading::UNLIT ? 0.0f : 1.0f},
    };
    // Fog hides a light by taking it away, not by shining itself.
    const Fog fog = look.fog.value_or(Fog{});
    const Color fogColor = look.blend == Blend::ADD ? Color{} : fog.color;
    const float fogKind = fog.isAllAround ? 2.0f : 1.0f;
    const LookUniforms lookUniforms{
        .fogColor = With(fogColor),
        .fogAndShading =
            {
                fog.start,
                fog.end,
                look.fog ? fogKind : 0.0f,
                look.shading == Shading::FLAT ? 1.0f : 0.0f,
            },
    };
    SDL_PushGPUVertexUniformData(commands, 0, &object, sizeof object);
    SDL_PushGPUFragmentUniformData(commands, 0, &lookUniforms,
                                   sizeof lookUniforms);

    const GpuPipeline& solid =
        look.blend == Blend::ADD ? pipelines.adding : pipelines.covering;
    SDL_BindGPUGraphicsPipeline(
        pass, look.wireframe ? pipelines.wires.get() : solid.get());
    const SDL_GPUBufferBinding buffer{.buffer = item.mesh->buffer.get()};
    SDL_BindGPUVertexBuffers(pass, 0, &buffer, 1);
    const Texture& texture = item.texture == nullptr ? white : *item.texture;
    const SDL_GPUTextureSamplerBinding binding{
        .texture = texture.texture.get(),
        .sampler = smoothing.isSmoothFarAway ? smoothSampler.get()
                                             : plainSampler.get(),
    };
    SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
    SDL_DrawGPUPrimitives(pass, item.mesh->cornerCount, 1, 0, 0);
  }

  void Renderer::DrawFlat(const FlatItem& item, float width, float height,
                          SDL_GPUCommandBuffer* commands,
                          SDL_GPURenderPass* pass) {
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
    const GpuPipeline& pipeline = item.blend == Blend::ADD
                                      ? pipelines.flatAdding
                                      : pipelines.flatCovering;
    SDL_BindGPUGraphicsPipeline(pass, pipeline.get());
    const SDL_GPUTextureSamplerBinding binding{
        .texture = texture.texture.get(),
        .sampler = plainSampler.get(),
    };
    SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
    SDL_DrawGPUPrimitives(pass, 6, 1, 0, 0);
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
