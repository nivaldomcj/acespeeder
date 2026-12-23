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
# nothing half done. After a change here, delete _deps/sdl3-* and
# CMakeFiles/fc-*/sdl3 in the build folders.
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

# Vulkan's drivers queue several finished pictures too. Most can say when one
# is on the screen, and then the next is not begun before. Only as many queue
# as the screen needs to get a new one at each of its steps.
set(file src/gpu/vulkan/SDL_gpu_vulkan.c)
file(READ ${file} text)
replace_in_text(
"    Uint8 EXT_texture_compression_astc_hdr;
} VulkanExtensions;
"
"    Uint8 EXT_texture_compression_astc_hdr;
    Uint8 KHR_present_id;
    Uint8 KHR_present_wait;
} VulkanExtensions;
")
replace_in_text(
" else CHECK(EXT_texture_compression_astc_hdr)
"
" else CHECK(EXT_texture_compression_astc_hdr) else CHECK(KHR_present_id) else CHECK(KHR_present_wait)
")
replace_in_text(
"        supports->EXT_texture_compression_astc_hdr);
"
"        supports->EXT_texture_compression_astc_hdr +
        supports->KHR_present_id +
        supports->KHR_present_wait);
")
replace_in_text(
"    CHECK(EXT_texture_compression_astc_hdr)
#undef CHECK
"
"    CHECK(EXT_texture_compression_astc_hdr)
    CHECK(KHR_present_id)
    CHECK(KHR_present_wait)
#undef CHECK
")
replace_in_text(
"    Uint32 frameCounter;
} WindowData;
"
"    Uint32 frameCounter;

    // The pictures handed over so far; the one to wait for, 0 if none;
    // whether the wait for it was given up; and how many may queue.
    Uint64 lastPicture;
    Uint64 awaitedPicture;
    bool isPictureLate;
    Uint32 queueLength;
    // When the last wait ended; how much the screen's steps without a new
    // picture weigh; when to try with a shorter queue; and how long after
    // the queue had to grow again.
    Uint64 lastWaitEnd;
    Uint32 missedSteps;
    Uint64 queueEnd;
    Uint64 queueTime;
} WindowData;
")
replace_in_text(
"    VulkanExtensions supports;
    bool supportsDebugUtils;
"
"    VulkanExtensions supports;
    PFN_vkWaitForPresentKHR waitForPicture;
    bool supportsDebugUtils;
")
replace_in_text(
"    vulkanResult = renderer->vkCreateDevice(
"
"    // Some drivers may have the extensions, but not the features.
    VkPhysicalDevicePresentIdFeaturesKHR presentId = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR, NULL, VK_FALSE };
    VkPhysicalDevicePresentWaitFeaturesKHR presentWait = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR, &presentId, VK_FALSE };
    if (renderer->supports.KHR_present_id && renderer->supports.KHR_present_wait) {
        VkPhysicalDeviceFeatures2 waitFeatures = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &presentWait };
        const PFN_vkGetPhysicalDeviceFeatures2KHR getFeatures = (PFN_vkGetPhysicalDeviceFeatures2KHR)vkGetInstanceProcAddr(renderer->instance, \"vkGetPhysicalDeviceFeatures2KHR\");
        if (getFeatures != NULL) {
            getFeatures(renderer->physicalDevice, &waitFeatures);
        }
    }
    const bool canWait = presentId.presentId && presentWait.presentWait;
    if (canWait) {
        presentId.pNext = (void *)deviceCreateInfo.pNext;
        deviceCreateInfo.pNext = &presentWait;
    }

    vulkanResult = renderer->vkCreateDevice(
")
replace_in_text(
"#include \"SDL_gpu_vulkan_vkfuncs.h\"

    renderer->vkGetDeviceQueue(
"
"#include \"SDL_gpu_vulkan_vkfuncs.h\"
    renderer->waitForPicture = canWait ? (PFN_vkWaitForPresentKHR)renderer->vkGetDeviceProcAddr(renderer->logicalDevice, \"vkWaitForPresentKHR\") : NULL;

    renderer->vkGetDeviceQueue(
")
replace_in_text(
"        &windowData->swapchain);

    if (swapchainCreateInfo.oldSwapchain != VK_NULL_HANDLE) {
"
"        &windowData->swapchain);
    windowData->awaitedPicture = 0;
    windowData->isPictureLate = false;
    windowData->queueLength = 0;
    windowData->missedSteps = 0;
    windowData->queueTime = SDL_SECONDS_TO_NS(2);

    if (swapchainCreateInfo.oldSwapchain != VK_NULL_HANDLE) {
")
replace_in_text(
"static bool VULKAN_INTERNAL_AcquireSwapchainTexture(
    bool block,
"
"// Waits until the last picture is on the screen, or one before it.
static void VULKAN_INTERNAL_WaitForPicture(
    VulkanRenderer *renderer,
    WindowData *windowData)
{
    // A desktop that doesn't show the window, or never says when it did,
    // holds the game up once; then only that picture is asked for again.
    const Uint64 timeout = windowData->isPictureLate ? 0 : SDL_MS_TO_NS(100);
    windowData->isPictureLate = renderer->waitForPicture(
        renderer->logicalDevice,
        windowData->swapchain,
        windowData->awaitedPicture,
        timeout) == VK_TIMEOUT;

    // A picture that needs more than one of the screen's steps would leave
    // steps without a new picture. Where more than a tenth of them go so,
    // one more may queue. It may have been the desktop that was slow, so
    // one less is tried again, for three such steps at most: after 2 s, and
    // later and later if that doesn't last.
    const Uint32 weight = 10;
    const Uint32 mostMissed = 20 * weight;
    const Uint64 now = SDL_GetTicksNS();
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(windowData->window));
    // Where nobody knows the step, as many may queue as without us.
    const bool isStepKnown = mode != NULL && mode->refresh_rate > 0.0f;
    const double steps = isStepKnown ? (double)(now - windowData->lastWaitEnd) / SDL_NS_PER_SECOND * mode->refresh_rate : 2.0;
    windowData->lastWaitEnd = now;
    if (steps > 1.5) {
        windowData->missedSteps += weight;
    } else if (windowData->missedSteps > 0) {
        windowData->missedSteps -= 1;
    }
    if (windowData->missedSteps >= mostMissed && windowData->queueLength < MAX_FRAMES_IN_FLIGHT) {
        windowData->queueLength += 1;
        windowData->missedSteps = 0;
        windowData->queueEnd = now + windowData->queueTime;
        windowData->queueTime = SDL_min(2 * windowData->queueTime, SDL_SECONDS_TO_NS(64));
    } else if (windowData->queueLength > 0 && now > windowData->queueEnd) {
        windowData->queueLength -= 1;
        windowData->missedSteps = mostMissed - 3 * weight;
        windowData->queueEnd = now + windowData->queueTime;
    }
}

static bool VULKAN_INTERNAL_AcquireSwapchainTexture(
    bool block,
")
replace_in_text(
"    // Finally, try to acquire!
"
"    if (block && renderer->waitForPicture != NULL && windowData->awaitedPicture != 0) {
        VULKAN_INTERNAL_WaitForPicture(renderer, windowData);
    }

    // Finally, try to acquire!
")
replace_in_text(
"        presentInfo.pNext = NULL;
        presentInfo.pWaitSemaphores =
"
"        presentData->windowData->lastPicture += 1;
        const VkPresentIdKHR picture = { VK_STRUCTURE_TYPE_PRESENT_ID_KHR, NULL, 1, &presentData->windowData->lastPicture };
        presentInfo.pNext = renderer->waitForPicture != NULL ? &picture : NULL;
        presentInfo.pWaitSemaphores =
")
replace_in_text(
"            // If presenting, the swapchain is using the in-flight fence
"
"            if (!presentData->windowData->isPictureLate) {
                presentData->windowData->awaitedPicture = presentData->windowData->lastPicture - presentData->windowData->queueLength;
            }
            // If presenting, the swapchain is using the in-flight fence
")
# Android changes the window's size from a thread of its own, also while SDL
# makes the surface for it, and SDL would keep the old size for good.
replace_in_text(
"    // If window data marked as needing swapchain recreate, try to recreate
"
"#ifdef SDL_PLATFORM_ANDROID
    int windowWidth = 0;
    int windowHeight = 0;
    SDL_GetWindowSizeInPixels(window, &windowWidth, &windowHeight);
    if ((Uint32)windowWidth != windowData->swapchainCreateWidth || (Uint32)windowHeight != windowData->swapchainCreateHeight) {
        windowData->needsSwapchainRecreate = true;
        windowData->swapchainCreateWidth = (Uint32)windowWidth;
        windowData->swapchainCreateHeight = (Uint32)windowHeight;
    }
#endif

    // If window data marked as needing swapchain recreate, try to recreate
")
file(WRITE ${file} "${text}")

# On Android SDL asks every three seconds which gamepads are there, and a
# race would go on that long without its driver. The app has the list at
# hand, so asking costs next to nothing.
set(file src/joystick/android/SDL_sysjoystick.c)
file(READ ${file} text)
replace_in_text(
  "timeout = now + 3000;"
  "timeout = now + 250; // Was: 3000."
)
file(WRITE ${file} "${text}")

# The samples that smooth the edges are averaged at the end of a picture and
# never read again. Apple's graphics processors can keep them to themselves,
# which saves some 350 MB on a large screen; SDL gives them memory. We never
# load or store such a texture, which this doesn't allow.
set(file src/gpu/metal/SDL_gpu_metal.m)
file(READ ${file} text)
replace_in_text(
"    textureDescriptor.storageMode = MTLStorageModePrivate;

    textureDescriptor.usage = 0;
"
"    textureDescriptor.storageMode = MTLStorageModePrivate;
#if !TARGET_OS_SIMULATOR
    if (createinfo->sample_count > SDL_GPU_SAMPLECOUNT_1) {
        if (@available(macOS 11.0, *)) {
            if ([renderer->device supportsFamily:MTLGPUFamilyApple3]) {
                textureDescriptor.storageMode = MTLStorageModeMemoryless;
            }
        }
    }
#endif

    textureDescriptor.usage = 0;
")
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
