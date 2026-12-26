#include "render/gpu/GpuParts.hpp"

#include <algorithm>
#include <cmath>

namespace ace::render {

  namespace {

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

    LightUniforms LightUniformsOf(const Light& light) {
      return {
          .above = With(light.above),
          .around = With(light.around),
          .below = With(light.below),
          .color = With(light.color),
          .direction = With(light.direction),
      };
    }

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

  }  // namespace

  Float4 With(const math::Vector3& vector, float fourth) {
    return {vector.x, vector.y, vector.z, fourth};
  }

  Float4 With(const Color& color, float fourth) {
    return {color.red, color.green, color.blue, fourth};
  }

  ObjectUniforms ObjectUniformsOf(const SceneItem& item) {
    const Look& look = item.look;
    const bool isLit = look.shading != Shading::UNLIT || look.isUnderSky;
    return {
        .toWorld = ToWorldMatrix(item.placement),
        .specular = With(look.gloss.specular, look.gloss.power),
        .emissive = With(look.gloss.emissive),
        .tint = With(look.tint),
        .texturePlace = {look.scaleU, look.scaleV, look.moveU, look.moveV},
        .lit = {isLit ? 1.0f : 0.0f, look.mirror.value_or(Mirror{}).bend},
    };
  }

  ViewUniforms ViewUniformsOf(const Scene& scene, float aspect,
                              const Light& light) {
    return {
        .toClip = ToClipMatrix(scene.camera, aspect),
        .viewer = With(scene.camera.position),
        .light = LightUniformsOf(light),
        .skyLight = LightUniformsOf(scene.skyLight),
    };
  }

  Ball BallAround(const Mesh& mesh, const Placement& placement) {
    const auto& [position, orientation, scale] = placement;
    const auto& [middle, radius] = mesh.Around();
    const math::Vector3 scaled{
        .x = scale.x * middle.x,
        .y = scale.y * middle.y,
        .z = scale.z * middle.z,
    };
    return {
        .middle = position + ToWorld(scaled, orientation),
        .radius = radius * std::max({
                               std::abs(scale.x),
                               std::abs(scale.y),
                               std::abs(scale.z),
                           }),
    };
  }

  Ball BallAround(const SceneItem& item) {
    return BallAround(*item.mesh, item.placement);
  }

  Float4 FogUniformsOf(const Look& look) {
    const Fog fog = look.fog.value_or(Fog{});
    const float kind = fog.isAllAround ? 2.0f : 1.0f;
    return {
        fog.start,
        fog.end,
        look.fog ? kind : 0.0f,
        look.shading == Shading::FLAT ? 1.0f : 0.0f,
    };
  }

  GpuShader MakeShader(SDL_GPUDevice* device, const ShaderCode& code,
                       SDL_GPUShaderStage stage, std::uint32_t samplers,
                       std::uint32_t uniforms) {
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
        .num_uniform_buffers = uniforms,
    };
    return Checked(GpuShader(SDL_CreateGPUShader(device, &info), {device}),
                   "SDL_CreateGPUShader");
  }

  GpuPipeline MakeMeshPipeline(SDL_GPUDevice* device, const GpuShader& vertex,
                               const GpuShader& fragment,
                               const PipelineKind& kind) {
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
    const bool isShade = kind.blend == Blend::SHADE;
    const SDL_GPUColorTargetDescription target{
        .format = kind.format,
        .blend_state =
            {
                .src_color_blendfactor = isShade ? SDL_GPU_BLENDFACTOR_ZERO
                                                 : SDL_GPU_BLENDFACTOR_ONE,
                .dst_color_blendfactor =
                    isShade ? SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR
                            : SDL_GPU_BLENDFACTOR_ONE,
                .color_blend_op = SDL_GPU_BLENDOP_ADD,
                .src_alpha_blendfactor = isShade ? SDL_GPU_BLENDFACTOR_ZERO
                                                 : SDL_GPU_BLENDFACTOR_ONE,
                .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                // How sharp it stays (Rush.frag.hlsl): added light can only
                // make it more so.
                .alpha_blend_op = kind.blend == Blend::ADD
                                      ? SDL_GPU_BLENDOP_MAX
                                      : SDL_GPU_BLENDOP_ADD,
                .enable_blend = kind.blend != Blend::COVER,
            },
    };
    const SDL_GPUGraphicsPipelineCreateInfo info{
        .vertex_shader = vertex.get(),
        .fragment_shader = fragment.get(),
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
                .fill_mode = kind.wireframe ? SDL_GPU_FILLMODE_LINE
                                            : SDL_GPU_FILLMODE_FILL,
                .cull_mode = kind.isForShadows ? SDL_GPU_CULLMODE_NONE
                                               : SDL_GPU_CULLMODE_BACK,
                .front_face = SDL_GPU_FRONTFACE_CLOCKWISE,
                // What is nearer than the camera's near is cut off.
                .enable_depth_clip = true,
            },
        .multisample_state = {.sample_count = kind.samples},
        .depth_stencil_state =
            {
                // A scene's distances are turned around: ToClipMatrix.
                .compare_op = kind.isForShadows
                                  ? SDL_GPU_COMPAREOP_LESS
                                  : SDL_GPU_COMPAREOP_GREATER_OR_EQUAL,
                .enable_depth_test = true,
                // Light and shade don't hide what is drawn behind them later.
                .enable_depth_write = kind.blend == Blend::COVER,
            },
        .target_info =
            {
                .color_target_descriptions = &target,
                .num_color_targets = kind.isForShadows ? 0U : 1U,
                .depth_stencil_format = DEPTH_FORMAT,
                .has_depth_stencil_target = true,
            },
    };
    return Checked(
        GpuPipeline(SDL_CreateGPUGraphicsPipeline(device, &info), {device}),
        "SDL_CreateGPUGraphicsPipeline");
  }

  GpuPipeline MakeFlatPipeline(SDL_GPUDevice* device, const GpuShader& vertex,
                               const GpuShader& fragment,
                               const PipelineKind& kind) {
    const SDL_GPUColorTargetDescription target{
        .format = kind.format,
        .blend_state =
            {
                .src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .dst_color_blendfactor =
                    kind.blend == Blend::ADD
                        ? SDL_GPU_BLENDFACTOR_ONE
                        : SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                .color_blend_op = SDL_GPU_BLENDOP_ADD,
                .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO,
                .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
                .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
                .enable_blend = !kind.replaces,
            },
    };
    const SDL_GPUGraphicsPipelineCreateInfo info{
        .vertex_shader = vertex.get(),
        .fragment_shader = fragment.get(),
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        // Nothing lies outside here, and older phones know no other way.
        .rasterizer_state = {.enable_depth_clip = true},
        .multisample_state = {.sample_count = kind.samples},
        .target_info =
            {
                .color_target_descriptions = &target,
                .num_color_targets = 1,
                .depth_stencil_format = kind.hasDepth
                                            ? DEPTH_FORMAT
                                            : SDL_GPU_TEXTUREFORMAT_INVALID,
                .has_depth_stencil_target = kind.hasDepth,
            },
    };
    return Checked(
        GpuPipeline(SDL_CreateGPUGraphicsPipeline(device, &info), {device}),
        "SDL_CreateGPUGraphicsPipeline");
  }

  GpuTexture MakeTexture(SDL_GPUDevice* device, SDL_GPUTextureFormat format,
                         SDL_GPUTextureUsageFlags usage, std::uint32_t width,
                         std::uint32_t height, std::uint32_t sizes,
                         SDL_GPUSampleCount samples) {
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

  PassState::PassState(SDL_GPURenderPass* pass) : pass(pass) {}

  SDL_GPURenderPass* PassState::Pass() const {
    return pass;
  }

  void PassState::Use(SDL_GPUGraphicsPipeline* next) {
    if (pipeline != next) {
      pipeline = next;
      SDL_BindGPUGraphicsPipeline(pass, pipeline);
    }
  }

  void PassState::Read(SDL_GPUTexture* next, SDL_GPUSampler* nextSampler) {
    if (texture == next && sampler == nextSampler) {
      return;
    }
    texture = next;
    sampler = nextSampler;
    const SDL_GPUTextureSamplerBinding binding{
        .texture = texture,
        .sampler = sampler,
    };
    SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
  }

  void Fit(SDL_GPUDevice* device, Layer& layer, const LayerKind& kind) {
    if (layer.texture && layer.width == kind.width &&
        layer.height == kind.height && layer.samples == kind.samples) {
      return;
    }
    // The old one first: two large ones may be too much.
    layer = {};
    layer = {
        .texture = MakeTexture(device, kind.format, kind.usage, kind.width,
                               kind.height, 1, kind.samples),
        .width = kind.width,
        .height = kind.height,
        .samples = kind.samples,
    };
  }

}  // namespace ace::render
