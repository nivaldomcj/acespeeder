#include "render/gpu/ShadowMap.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ace::render {

  namespace {

    // clang-format off
#include "render/shaders/Shaders.inc"
    // clang-format on

    // How far each picture reaches from its middle, which lies this part of
    // that ahead of the viewer.
    constexpr std::array<float, 3> RADII{330.0f, 1650.0f, 12'000.0f};
    constexpr float AHEAD = 0.75f;

    // How far before and behind the viewer the light sees: as far as a course
    // reaches.
    constexpr float DEPTH = 40'000.0f;

    // The light's own axes. It shines along the last.
    math::Orientation AxesOf(const math::Vector3& direction) {
      constexpr float ALMOST_DOWN = 0.99f;
      const math::Vector3 beside = std::abs(direction.y) > ALMOST_DOWN
                                       ? math::Vector3{.z = 1.0f}
                                       : math::Vector3{.y = 1.0f};
      const math::Vector3 right = Normalized(Cross(beside, direction));
      return {
          .right = right,
          .up = Cross(direction, right),
          .forward = direction,
      };
    }

  }  // namespace

  ShadowMap::ShadowMap(const Gpu& gpu) : device(gpu.Device()) {
    Check(SDL_GPUTextureSupportsFormat(
              device, DEPTH_FORMAT, SDL_GPU_TEXTURETYPE_2D,
              SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET |
                  SDL_GPU_TEXTUREUSAGE_SAMPLER),
          "SDL_GPUTextureSupportsFormat");
    pipeline = MakeMeshPipeline(device,
                                MakeShader(device,
                                           {
                                               .metal = PLAIN_VERT_MSL,
                                               .vulkan = PLAIN_VERT_SPIRV,
                                               .direct3d = PLAIN_VERT_DXIL,
                                           },
                                           SDL_GPU_SHADERSTAGE_VERTEX, 0, 2),
                                MakeShader(device,
                                           {
                                               .metal = DEPTH_FRAG_MSL,
                                               .vulkan = DEPTH_FRAG_SPIRV,
                                               .direct3d = DEPTH_FRAG_DXIL,
                                           },
                                           SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0),
                                {.isForShadows = true});
    const SDL_GPUSamplerCreateInfo info{
        .min_filter = SDL_GPU_FILTER_LINEAR,
        .mag_filter = SDL_GPU_FILTER_LINEAR,
        .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
        .compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL,
        .enable_compare = true,
    };
    sampler = Checked(GpuSampler(SDL_CreateGPUSampler(device, &info), {device}),
                      "SDL_CreateGPUSampler");
  }

  void ShadowMap::Rest() {
    throwers.clear();
    depths = {};
  }

  void ShadowMap::Prepare(const Scene& scene, SDL_GPUCommandBuffer* commands) {
    throwers.clear();
    if (!scene.shadows || scene.shadows->casters.empty()) {
      return;
    }
    Arrange(scene, *scene.shadows);
    const std::uint32_t side = scene.shadows->pixels;
    const std::uint32_t width = side * static_cast<std::uint32_t>(parts);
    try {
      Check(width * side < tooMany, "too many pixels");
      Fit(device, depths,
          {
              .format = DEPTH_FORMAT,
              .usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET |
                       SDL_GPU_TEXTUREUSAGE_SAMPLER,
              .width = width,
              .height = side,
          });
    } catch (const RenderError& error) {
      if (width * side < tooMany) {
        SDL_Log("%s: no shadows thrown", error.what());
        tooMany = width * side;
      }
      throwers.clear();
      return;
    }
    const SDL_GPUDepthStencilTargetInfo target{
        .texture = depths.texture.get(),
        .clear_depth = 1.0f,
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_STORE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
    };
    SDL_GPURenderPass* const pass =
        SDL_BeginGPURenderPass(commands, nullptr, 0, &target);
    SDL_BindGPUGraphicsPipeline(pass, pipeline.get());
    for (std::size_t part = 0; part < parts; ++part) {
      DrawPart(part, commands, pass);
    }
    SDL_EndGPURenderPass(pass);
    SDL_PushGPUFragmentUniformData(commands, 1, &uniforms, sizeof uniforms);
  }

  void ShadowMap::Arrange(const Scene& scene, const ThrownShadows& shadows) {
    light = AxesOf(shadows.direction);
    viewer = scene.camera.position;
    const auto side = static_cast<float>(shadows.pixels);
    // As many pictures as it takes to reach so far.
    const auto* const last = std::ranges::lower_bound(RADII, shadows.reach);
    parts = std::min(static_cast<std::size_t>(last - RADII.begin()) + 1,
                     RADII.size());
    uniforms = {
        .right = With(light.right, static_cast<float>(parts)),
        .up = With(light.up, side),
        .ahead = With(light.forward, DEPTH),
        .left = With(shadows.left),
    };
    for (std::size_t part = 0; part < parts; ++part) {
      const float radius = RADII.at(part);
      const float pixel = 2.0f * radius / side;
      const math::Vector3 middle =
          viewer + AHEAD * radius * scene.camera.orientation.forward;
      // It moves by whole pixels, or edges would tremble as the viewer does.
      const auto along = [&](const math::Vector3& axis) {
        return std::floor(Dot(middle, axis) / pixel) * pixel -
               Dot(viewer, axis);
      };
      uniforms.parts.at(part) = {along(light.right), along(light.up), pixel};
    }
    for (const Caster& caster : shadows.casters) {
      throwers.push_back({
          .caster = caster,
          .ball = BallAround(*caster.mesh, caster.placement),
      });
    }
  }

  void ShadowMap::DrawPart(std::size_t part, SDL_GPUCommandBuffer* commands,
                           SDL_GPURenderPass* pass) const {
    const std::uint32_t side = depths.height;
    const auto left = static_cast<std::uint32_t>(part) * side;
    const SDL_GPUViewport viewport{
        .x = static_cast<float>(left),
        .w = static_cast<float>(side),
        .h = static_cast<float>(side),
        .max_depth = 1.0f,
    };
    const SDL_Rect inside{
        .x = static_cast<int>(left),
        .w = static_cast<int>(side),
        .h = static_cast<int>(side),
    };
    SDL_SetGPUViewport(pass, &viewport);
    SDL_SetGPUScissor(pass, &inside);
    const auto& [right, up, ahead] = light;
    const auto& [x, y, pixel, unused] = uniforms.parts.at(part);
    const float radius = 0.5f * static_cast<float>(side) * pixel;
    const auto row = [&](const math::Vector3& axis) {
      return Float4{
          Dot(axis, right) / radius,
          Dot(axis, up) / radius,
          0.5f * Dot(axis, ahead) / DEPTH,
          0.0f,
      };
    };
    const ViewUniforms view{
        .toClip =
            {
                row({.x = 1.0f}),
                row({.y = 1.0f}),
                row({.z = 1.0f}),
                {
                    -(x + Dot(viewer, right)) / radius,
                    -(y + Dot(viewer, up)) / radius,
                    0.5f - 0.5f * Dot(viewer, ahead) / DEPTH,
                    1.0f,
                },
            },
    };
    SDL_PushGPUVertexUniformData(commands, VIEW_SLOT, &view, sizeof view);
    for (const auto& [caster, ball] : throwers) {
      const math::Vector3 away = ball.middle - viewer;
      const float far =
          std::max(std::abs(Dot(away, right) - x), std::abs(Dot(away, up) - y));
      if (far > radius + ball.radius) {
        continue;
      }
      const ObjectUniforms object = ObjectUniformsOf(
          {.mesh = caster.mesh, .placement = caster.placement});
      SDL_PushGPUVertexUniformData(commands, 0, &object, sizeof object);
      const SDL_GPUBufferBinding buffer{.buffer = caster.mesh->buffer.get()};
      SDL_BindGPUVertexBuffers(pass, 0, &buffer, 1);
      SDL_DrawGPUPrimitives(pass, caster.mesh->cornerCount, 1, 0, 0);
    }
  }

  std::optional<ShadowMap::Place> ShadowMap::PlaceOn(
      const SceneItem& item) const {
    const Look& look = item.look;
    if (throwers.empty() || look.shadowed <= 0.0f || look.wireframe ||
        look.blend != Blend::COVER) {
      return std::nullopt;
    }
    const Ball ball = BallAround(item);
    // The last picture's farthest corner.
    constexpr float TO_CORNER = std::numbers::sqrt2_v<float>;
    if (Length(ball.middle - viewer) - ball.radius >
        (AHEAD + TO_CORNER) * RADII.at(parts - 1)) {
      return std::nullopt;
    }
    // Soft edges reach a little farther than what throws them.
    const float edge = 3.0f * uniforms.parts.at(parts - 1).at(2);
    std::optional<Place> place;
    for (const auto& [caster, thrower] : throwers) {
      const math::Vector3 between = ball.middle - thrower.middle;
      const float both = ball.radius + thrower.radius + edge;
      const float along = Dot(between, light.forward);
      if (along < -both || along - both > caster.reach ||
          Length(between - along * light.forward) > both) {
        continue;
      }
      const math::Vector3 away = thrower.middle - viewer;
      const float x = Dot(away, light.right);
      const float y = Dot(away, light.up);
      const float wide = thrower.radius + edge;
      const Float4 one{x - wide, y - wide, x + wide, y + wide};
      const auto [all, farthest] = place.value_or(Place{.within = one});
      const float end = Dot(away, light.forward) + caster.reach;
      place = {
          .within =
              {
                  std::min(all.at(0), one.at(0)),
                  std::min(all.at(1), one.at(1)),
                  std::max(all.at(2), one.at(2)),
                  std::max(all.at(3), one.at(3)),
              },
          .farthest = place ? std::max(farthest, end) : end,
      };
    }
    return place;
  }

  void ShadowMap::Read(SDL_GPURenderPass* pass, std::uint32_t number) const {
    const SDL_GPUTextureSamplerBinding binding{
        .texture = depths.texture.get(),
        .sampler = sampler.get(),
    };
    SDL_BindGPUFragmentSamplers(pass, number, &binding, 1);
  }

}  // namespace ace::render
