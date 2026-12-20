---
name: gpu-shaders
description: Write or change a shader, a pipeline or anything else that talks to SDL3's GPU API in src/render. Use when adding a shader, changing what one reads, adding a blend or depth mode, or when a picture is black, mirrored, upside down or different between Metal, Vulkan and Direct3D 12.
---

# Shaders for SDL3's GPU API

One source in HLSL, in `src/render/shaders`, makes every version. `scripts/shaders.sh` compiles it to SPIR-V (Vulkan) with `glslangValidator`, and that to Metal's language with `spirv-cross`, and it compiles the same source to DXIL (Direct3D 12) with Microsoft's `dxc`, all into `src/render/Shaders.inc`, which is committed.

## Change a shader

1. Edit the `.hlsl` file. A new file is called `<Name>.vert.hlsl` or `<Name>.frag.hlsl`, has one function `main`, and becomes the constants `<NAME>_VERT_SPIRV`, `<NAME>_VERT_MSL`, `<NAME>_VERT_DXIL` and so on.
2. Keep the C++ side in step: the structs sent with `SDL_PushGPUVertexUniformData` and `SDL_PushGPUFragmentUniformData`, the vertex attributes, and the counts of samplers and uniform buffers in `SDL_GPUShaderCreateInfo`. Nothing checks these against the shader. A wrong count or layout shows as a black or garbled picture, or as a message from the validation layer.
3. Run `scripts/shaders.sh` and look at the picture: `build/dev/ace_viewer 1-1 --picture view.png`.
4. Test what it draws in `tests/render`: draw a small scene into memory and compare pixels, with a tolerance, because graphics processors round differently.
5. Look at it through Vulkan too (the command is in `docs/dev.md`). Metal and Vulkan should differ by no more than 1 or 2 of 255. On Windows `ace_tests` draws the same small scenes with Direct3D 12 and, with `SDL_GPU_DRIVER=vulkan`, with Vulkan; Wine on a Mac has neither, so those tests need a PC.

## Where things are bound

SDL fixes the register spaces, and a wrong one fails without a clear message:

| Stage    | Textures and samplers | Uniforms       |
| -------- | --------------------- | -------------- |
| vertex   | `space0`              | `space1`       |
| fragment | `space2`              | `space3`       |

- A texture and its sampler share a number: `register(t0, space2)` with `register(s0, space2)`.
- Vertex inputs are `TEXCOORD0`, `TEXCOORD1`...: the number is the attribute's `location`.
- The vertex shader's outputs and the fragment shader's inputs are listed in the same order with the same names.
- In Metal's version the function is called `main0`, because `spirv-cross` renames `main`. In SPIR-V it stays `main`.

## Numbers

- Matrices are `row_major` and used as `mul(vector, matrix)`, so the C++ side sends rows, as Direct3D did.
- Use `float4` for everything in a uniform block. A `float3` followed by something else is padded in ways that are easy to get wrong in C++.
- SDL's screen space is the same on every backend: x and y from -1 to 1 with y up, z from 0 (near) to 1 (far). Textures start at the top left. Never flip anything for one backend only.
- The game's axes are left-handed (x right, y up, z forward), and a face's front has its corners clockwise.

## What went wrong before

- **Lettering upside down or mirrored.** The textures that `.x` files name are stored with the bottom row first, so `DrawnModel` turns their v around. The road's textures and those the game gives its effects are upright. Find out which kind a new texture is before touching the shader.
- **One colour per triangle.** `nointerpolation` takes the first corner's value on Metal, Vulkan and Direct3D 12, as the original did. The order of a triangle's corners therefore matters: keep the corner that gives the colour first.
- **Fog.** It is worked out for each pixel from the distance ahead of the camera (the clip position's `w`), passed on in an ordinary value.
- **Shimmering in the distance.** The original has no smaller versions of its textures (mipmaps), so the port has none yet either. It is not a bug in the shader.
- **Halves.** A color that falls exactly between two values is rounded up by one graphics processor and down by another: let a test expect a value that isn't a half.
- **Validation.** Debug builds turn on SDL's debug mode and Metal's validation. Read the program's output before guessing.
