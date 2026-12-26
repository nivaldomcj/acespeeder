#include "render/gpu/Glow.hpp"

#include "render/gpu/GpuParts.hpp"

#include <algorithm>
#include <cmath>

namespace ace::render {

  namespace {

    // clang-format off
#include "render/shaders/Shaders.inc"
    // clang-format on

    // Holds more than 1, so that a flame's white middle glows more than its
    // edge, and very little without steps.
    constexpr SDL_GPUTextureFormat LIGHT_FORMAT =
        SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    // What is added in the end is read once for every pixel of the screen, so
    // it is half as large.
    constexpr SDL_GPUTextureFormat BLURRED_FORMAT =
        SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

    // How high the small picture and the blurred one are. After the blur a
    // higher one, or one with smooth edges, looks the same and goes from
    // picture to picture as evenly.
    constexpr std::uint32_t HEIGHT = 90;

    // One of the blur's steps, in parts of the picture's height. Light goes
    // four of them far, and little of it as many as there are.
    constexpr float STEP = 3.5f / 270.0f;
    constexpr float STEPS = 8.0f;

    // What is farther away than this has no glow, which would be a few pixels
    // wide; it fades from half as far on.
    constexpr float FARTHEST = 5000.0f;

    // How much of the blurred picture is added.
    constexpr float STRENGTH = 1.2f;

    // What Shine.frag.hlsl calls Shine.
    struct ShineUniforms {
      Float4 fogAndShading;
      Float4 glow;
    };

    // Draws a part of a picture to the same part of a pass. look: the
    // fragment shader's uniforms.
    void Draw(PassState& state, SDL_GPUCommandBuffer* commands,
              SDL_GPUGraphicsPipeline* pipeline, const Layer& picture,
              SDL_GPUSampler* sampler, const Rectangle& part,
              const auto& look) {
      const auto& [left, top, right, bottom] = part;
      const FlatPlaceUniforms place{
          .to =
              {
                  2.0f * left - 1.0f,
                  1.0f - 2.0f * top,
                  2.0f * right - 1.0f,
                  1.0f - 2.0f * bottom,
              },
          .from = {left, top, right, bottom},
          .lean = {},
      };
      state.Use(pipeline);
      state.Read(picture.texture.get(), sampler);
      SDL_PushGPUVertexUniformData(commands, 0, &place, sizeof place);
      SDL_PushGPUFragmentUniformData(commands, 0, &look, sizeof look);
      SDL_DrawGPUPrimitives(state.Pass(), 6, 1, 0, 0);
    }

    constexpr Rectangle EVERYWHERE{.right = 1.0f, .bottom = 1.0f};

    // The part of the picture that a ball is in, at most; it can go beyond
    // the picture.
    Rectangle PartOf(const Ball& ball, const Camera& camera, float aspect) {
      const math::Vector3 there =
          ToLocal(ball.middle - camera.position, camera.orientation);
      const float front = there.z - ball.radius;
      if (front <= camera.near) {
        // All around the camera, for what is known here.
        return EVERYWHERE;
      }
      // Of what is seen there, half its height.
      const float nearHigh = front * camera.halfHeight;
      const float farHigh = (there.z + ball.radius) * camera.halfHeight;
      const auto lowest = [&](float middle, float wider) {
        const float edge = middle - ball.radius;
        return 0.5f +
               0.5f * edge / ((edge < 0.0f ? nearHigh : farHigh) * wider);
      };
      return {
          .left = lowest(there.x, aspect),
          .top = lowest(-there.y, 1.0f),
          .right = 1.0f - lowest(-there.x, aspect),
          .bottom = 1.0f - lowest(there.y, 1.0f),
      };
    }

    // The same of an item, by the corners of its box: closer than a ball where
    // something long is near the camera, as the player's flame is.
    Rectangle PartOf(const SceneItem& item, const Camera& camera,
                     float aspect) {
      const auto& [position, orientation, scale] = item.placement;
      const auto& [low, high] = item.mesh->Bounds();
      Rectangle part{.left = 1.0f, .top = 1.0f, .right = 0.0f, .bottom = 0.0f};
      for (const float x : {low.x, high.x}) {
        for (const float y : {low.y, high.y}) {
          for (const float z : {low.z, high.z}) {
            const math::Vector3 corner = position + ToWorld(
                                                        {
                                                            .x = scale.x * x,
                                                            .y = scale.y * y,
                                                            .z = scale.z * z,
                                                        },
                                                        orientation);
            const math::Vector3 there =
                ToLocal(corner - camera.position, camera.orientation);
            if (there.z <= camera.near) {
              return EVERYWHERE;
            }
            const float halfHigh = there.z * camera.halfHeight;
            const float across = 0.5f + 0.5f * there.x / (halfHigh * aspect);
            const float down = 0.5f - 0.5f * there.y / halfHigh;
            part = {
                .left = std::min(part.left, across),
                .top = std::min(part.top, down),
                .right = std::max(part.right, across),
                .bottom = std::max(part.bottom, down),
            };
          }
        }
      }
      return part;
    }

    // How far the blur takes light, in parts of the picture's height: and a
    // pixel of the small picture more, which is spread over many.
    constexpr float REACH = STEP * STEPS + 1.0f / static_cast<float>(HEIGHT);

  }  // namespace

  Glow::Glow(const Gpu& gpu) : device(gpu.Device()) {
    const GpuShader vertex = MakeShader(device,
                                        {
                                            .metal = PLAIN_VERT_MSL,
                                            .vulkan = PLAIN_VERT_SPIRV,
                                            .direct3d = PLAIN_VERT_DXIL,
                                        },
                                        SDL_GPU_SHADERSTAGE_VERTEX, 0, 2);
    const GpuShader shine = MakeShader(device,
                                       {
                                           .metal = SHINE_FRAG_MSL,
                                           .vulkan = SHINE_FRAG_SPIRV,
                                           .direct3d = SHINE_FRAG_DXIL,
                                       },
                                       SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
    const auto pipeline = [&](Blend blend) {
      return MakeMeshPipeline(device, vertex, shine,
                              {.format = LIGHT_FORMAT, .blend = blend});
    };
    covering = pipeline(Blend::COVER);
    adding = pipeline(Blend::ADD);
    const GpuShader flatVertex = MakeShader(device,
                                            {
                                                .metal = FLAT_VERT_MSL,
                                                .vulkan = FLAT_VERT_SPIRV,
                                                .direct3d = FLAT_VERT_DXIL,
                                            },
                                            SDL_GPU_SHADERSTAGE_VERTEX, 0);
    const GpuShader blur = MakeShader(device,
                                      {
                                          .metal = BLUR_FRAG_MSL,
                                          .vulkan = BLUR_FRAG_SPIRV,
                                          .direct3d = BLUR_FRAG_DXIL,
                                      },
                                      SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
    // Their targets aren't cleared first: what is left in them, which can be
    // anything, must not count.
    const auto blurring = [&](SDL_GPUTextureFormat format) {
      return MakeFlatPipeline(
          device, flatVertex, blur,
          {.format = format, .hasDepth = false, .replaces = true});
    };
    blurringAcross = blurring(LIGHT_FORMAT);
    blurringDown = blurring(BLURRED_FORMAT);
    const SDL_GPUSamplerCreateInfo info{
        .min_filter = SDL_GPU_FILTER_LINEAR,
        .mag_filter = SDL_GPU_FILTER_LINEAR,
        .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
        .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
    };
    sampler = Checked(GpuSampler(SDL_CreateGPUSampler(device, &info), {device}),
                      "SDL_CreateGPUSampler");
  }

  bool Glow::Prepare(const Scene& scene, const Area& area,
                     const Reading& reading, SDL_GPUCommandBuffer* commands) {
    if (isMissing || !scene.hasGlow) {
      return false;
    }
    const float aspect =
        static_cast<float>(area.width) / static_cast<float>(area.height);
    Sort(scene, aspect);
    if (shines.empty()) {
      return false;
    }
    try {
      FitLayers(area);
    } catch (const RenderError& error) {
      SDL_Log("%s: no glow", error.what());
      isMissing = true;
      return false;
    }
    DrawShining(scene, aspect, reading, commands);
    Blur(commands);
    return true;
  }

  void Glow::Sort(const Scene& scene, float aspect) {
    shines.clear();
    hides.clear();
    cells.Clear();
    const Camera& camera = scene.camera;
    const auto depthOf = [&](const Ball& ball) {
      return Dot(ball.middle - camera.position, camera.orientation.forward);
    };
    float farthest = 0.0f;
    for (const SceneItem& item : scene.items) {
      if (item.look.glow <= 0.0f) {
        continue;
      }
      const Ball ball = BallAround(item);
      const float away = Length(ball.middle - camera.position) - ball.radius;
      const float left = std::min(2.0f - 2.0f * away / FARTHEST, 1.0f);
      if (left <= 0.0f || !IsInSight(ball, camera, aspect)) {
        continue;
      }
      shines.push_back({.item = &item, .glow = left * item.look.glow});
      farthest = std::max(farthest, depthOf(ball) + ball.radius);
      const Rectangle part = PartOf(item, camera, aspect);
      cells.Mark({
          .left = part.left - REACH / aspect,
          .top = part.top - REACH,
          .right = part.right + REACH / aspect,
          .bottom = part.bottom + REACH,
      });
    }
    if (shines.empty()) {
      return;
    }
    // Light is added to what is there: last.
    std::ranges::stable_partition(shines, [](const Shining& shining) {
      return shining.item->look.blend == Blend::COVER;
    });
    for (const SceneItem& item : scene.items) {
      if (item.look.glow > 0.0f || item.look.blend != Blend::COVER) {
        continue;
      }
      const Ball ball = BallAround(item);
      if (depthOf(ball) - ball.radius < farthest &&
          IsInSight(ball, camera, aspect) &&
          cells.Meets(PartOf(ball, camera, aspect))) {
        hides.push_back(&item);
      }
    }
  }

  void Glow::FitLayers(const Area& area) {
    const std::uint32_t height = std::min(area.height, HEIGHT);
    const auto width =
        std::max(static_cast<std::uint32_t>(std::lround(
                     static_cast<double>(area.width) * height / area.height)),
                 1U);
    const auto fit = [&](Layer& layer, SDL_GPUTextureFormat format,
                         SDL_GPUTextureUsageFlags usage) {
      Fit(device, layer,
          {
              .format = format,
              .usage = usage,
              .width = width,
              .height = height,
          });
    };
    fit(depth, DEPTH_FORMAT, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET);
    constexpr SDL_GPUTextureUsageFlags READ_AND_DRAWN =
        SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    fit(shining, LIGHT_FORMAT, READ_AND_DRAWN);
    fit(blurredAcross, LIGHT_FORMAT, READ_AND_DRAWN);
    fit(blurred, BLURRED_FORMAT, READ_AND_DRAWN);
  }

  void Glow::DrawShining(const Scene& scene, float aspect,
                         const Reading& reading,
                         SDL_GPUCommandBuffer* commands) const {
    const SDL_GPUColorTargetInfo colorTarget{
        .texture = shining.texture.get(),
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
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
    const ViewUniforms view = ViewUniformsOf(scene, aspect, scene.light);
    SDL_PushGPUVertexUniformData(commands, VIEW_SLOT, &view, sizeof view);
    PassState state(pass);
    const auto draw = [&](const SceneItem& item, const Texture& texture) {
      const ObjectUniforms object = ObjectUniformsOf(item);
      SDL_PushGPUVertexUniformData(commands, 0, &object, sizeof object);
      const SDL_GPUBufferBinding buffer{.buffer = item.mesh->buffer.get()};
      SDL_BindGPUVertexBuffers(pass, 0, &buffer, 1);
      state.Read(texture.texture.get(), reading.sampler);
      SDL_DrawGPUPrimitives(pass, item.mesh->cornerCount, 1, 0, 0);
    };
    state.Use(covering.get());
    constexpr ShineUniforms BLACK{};
    SDL_PushGPUFragmentUniformData(commands, 0, &BLACK, sizeof BLACK);
    for (const SceneItem* const item : hides) {
      draw(*item, *reading.white);
    }
    for (const auto& [item, bright] : shines) {
      const Look& look = item->look;
      const ShineUniforms shine{
          .fogAndShading = FogUniformsOf(look),
          .glow = {bright, look.glowsInPlaces ? 1.0f : 0.0f},
      };
      SDL_PushGPUFragmentUniformData(commands, 0, &shine, sizeof shine);
      state.Use(look.blend == Blend::ADD ? adding.get() : covering.get());
      draw(*item, item->texture == nullptr ? *reading.white : *item->texture);
    }
    SDL_EndGPURenderPass(pass);
  }

  void Glow::Blur(SDL_GPUCommandBuffer* commands) const {
    const auto draw = [&](const Layer& source, const Layer& target,
                          const GpuPipeline& pipeline, const Float4& along) {
      const SDL_GPUColorTargetInfo colorTarget{
          .texture = target.texture.get(),
          .load_op = SDL_GPU_LOADOP_DONT_CARE,
          .store_op = SDL_GPU_STOREOP_STORE,
      };
      SDL_GPURenderPass* const pass =
          SDL_BeginGPURenderPass(commands, &colorTarget, 1, nullptr);
      PassState state(pass);
      Draw(state, commands, pipeline.get(), source, sampler.get(), EVERYWHERE,
           along);
      SDL_EndGPURenderPass(pass);
    };
    const float across = STEP * static_cast<float>(shining.height) /
                         static_cast<float>(shining.width);
    draw(shining, blurredAcross, blurringAcross, {across, 0.0f, 1.0f});
    draw(blurredAcross, blurred, blurringDown, {0.0f, STEP, STRENGTH});
  }

  void Glow::AddTo(PassState& state, SDL_GPUCommandBuffer* commands,
                   SDL_GPUGraphicsPipeline* pipeline) const {
    constexpr FlatLookUniforms AS_IT_IS{
        .tint = {1.0f, 1.0f, 1.0f, 1.0f},
        .bounds = {0.0f, 0.0f, 1.0f, 1.0f},
    };
    for (const Rectangle& part : cells.Rectangles()) {
      Draw(state, commands, pipeline, blurred, sampler.get(), part, AS_IT_IS);
    }
  }

}  // namespace ace::render
