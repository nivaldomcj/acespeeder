# The places quoted here are SDL 3.4.22's, or changed from them. Its notice:
#
# Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>
#
# This software is provided 'as-is', without any express or implied
# warranty.  In no event will the authors be held liable for any damages
# arising from the use of this software.
#
# Permission is granted to anyone to use this software for any purpose,
# including commercial applications, and to alter it and redistribute it
# freely, subject to the following restrictions:
#
# 1. The origin of this software must not be misrepresented; you must not
#    claim that you wrote the original software. If you use this software
#    in a product, an acknowledgment in the product documentation would be
#    appreciated but is not required.
# 2. Altered source versions must be plainly marked as such, and must not be
#    misrepresented as being the original software.
# 3. This notice may not be removed or altered from any source distribution.
#
# What we change in SDL's source, after it is unpacked. Each place must be
# there exactly once, or changed already: with another SDL this stops the
# build, and somebody has to look whether the change is still needed. A file
# is written only when all its places are found, so a stopped build leaves
# nothing half done. After a change here, delete the _deps/sdl3-* folders of
# the build folders.
#
#   cmake [-DSIMULATOR=ON] -P PatchSdl.cmake    in SDL's folder
cmake_minimum_required(VERSION 3.28)

# In ${text}, what the caller has read from ${file} and will write back.
function(replace_in_text old new)
  string(FIND "${text}" "${new}" found)
  if(found EQUAL -1)
    string(REPLACE "${old}" "" without "${text}")
    string(LENGTH "${text}" length)
    string(LENGTH "${without}" lengthWithout)
    string(LENGTH "${old}" lengthOld)
    math(EXPR count "(${length} - ${lengthWithout}) / ${lengthOld}")
    if(NOT count EQUAL 1)
      message(FATAL_ERROR
        "SDL has changed: ${file} has ${count} times, not once:\n${old}"
      )
    endif()
    string(REPLACE "${old}" "${new}" text "${text}")
    set(text "${text}" PARENT_SCOPE)
  endif()
endfunction()

# Windows queues several finished pictures, so the player would see each of
# them that much later. Direct3D can hold that at one, with a signal for
# when the next may come; SDL doesn't ask for it.
set(file src/gpu/d3d12/SDL_gpu_d3d12.c)
file(READ ${file} text)
replace_in_text(
"    SDL_GPUPresentMode present_mode;
    SDL_GPUSwapchainComposition swapchainComposition;
    DXGI_COLOR_SPACE_TYPE swapchainColorSpace;
"
"    HANDLE nextPicture;
    SDL_GPUPresentMode present_mode;
    SDL_GPUSwapchainComposition swapchainComposition;
    DXGI_COLOR_SPACE_TYPE swapchainColorSpace;
")
replace_in_text(
"    if (!IsWindow(dxgiHandle)) {
        return false;
    }
"
"    swapchainDesc.Flags |= DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;

    if (!IsWindow(dxgiHandle)) {
        return false;
    }
")
replace_in_text(
"    CHECK_D3D12_ERROR_AND_RETURN(\"Could not create IDXGISwapChain3\", false);
"
"    CHECK_D3D12_ERROR_AND_RETURN(\"Could not create IDXGISwapChain3\", false);
    IDXGISwapChain3_SetMaximumFrameLatency(swapchain3, 1);
    windowData->nextPicture =
        IDXGISwapChain3_GetFrameLatencyWaitableObject(swapchain3);
")
replace_in_text(
"        renderer->supportsTearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0);
    CHECK_D3D12_ERROR_AND_RETURN(\"Could not resize swapchain buffers\", false);
"
"        (renderer->supportsTearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0) |
            DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT);
    CHECK_D3D12_ERROR_AND_RETURN(\"Could not resize swapchain buffers\", false);
")
replace_in_text(
"    IDXGISwapChain_Release(windowData->swapchain);
    windowData->swapchain = NULL;
"
"    if (windowData->nextPicture != NULL) {
        CloseHandle(windowData->nextPicture);
        windowData->nextPicture = NULL;
    }
    IDXGISwapChain_Release(windowData->swapchain);
    windowData->swapchain = NULL;
")
replace_in_text(
"    if (windowData->inFlightFences[windowData->frameCounter] != NULL) {
        if (block) {
            // In VSYNC mode"
"    if (block && windowData->nextPicture != NULL) {
        // No longer than a second, should Windows never ask for one.
        WaitForSingleObjectEx(windowData->nextPicture, 1000, FALSE);
    }

    if (windowData->inFlightFences[windowData->frameCounter] != NULL) {
        if (block) {
            // In VSYNC mode")
file(WRITE ${file} "${text}")

# The simulator says it has an older graphics processor than SDL asks for,
# yet draws all we draw: there SDL doesn't ask.
if(SIMULATOR)
  set(file src/gpu/metal/SDL_gpu_metal.m)
  file(READ ${file} text)
  replace_in_text(
    "hasHardwareSupport = [device supportsFamily:MTLGPUFamilyApple3];"
    "hasHardwareSupport = true; // Was: whether it is an Apple3."
  )
  file(WRITE ${file} "${text}")
endif()
